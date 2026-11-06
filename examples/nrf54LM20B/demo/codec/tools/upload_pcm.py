#!/usr/bin/env python3
"""Upload raw 16 kHz signed LE16 mono PCM to the codec demo's external Flash."""
import argparse
import secrets
import struct
import sys
import time
import zlib
from pathlib import Path

MAGIC = b"LPCM"
HELLO, BEGIN, DATA, END, ABORT = range(1, 6)
CHUNK = 512


def encode(command, seq, payload=b""):
    if len(payload) > 1024:
        raise ValueError("Protocol payload too large")
    body = struct.pack("<BBHI", 1, command, len(payload), seq) + payload
    return MAGIC + body + struct.pack("<I", zlib.crc32(body))


class Link:
    def __init__(self, port, timeout=10.0):
        self.port = port
        self.timeout = timeout
        self.buffer = bytearray()
        self.seq = secrets.randbits(32)

    def receive(self, deadline):
        while time.monotonic() < deadline:
            pos = self.buffer.find(MAGIC)
            if pos < 0:
                self.buffer[:] = self.buffer[-3:]
            elif pos:
                del self.buffer[:pos]
            if self.buffer.startswith(MAGIC) and len(self.buffer) >= 12:
                version, command, size, seq = struct.unpack_from("<BBHI", self.buffer, 4)
                if version != 1 or size != 12:
                    del self.buffer[0]
                    continue
                total = 16 + size
                if len(self.buffer) >= total:
                    frame = bytes(self.buffer[:total])
                    if zlib.crc32(frame[4:-4]) != struct.unpack_from("<I", frame, total - 4)[0]:
                        del self.buffer[0]
                        continue
                    del self.buffer[:total]
                    return command, seq, struct.unpack_from("<iII", frame, 12)
            # A reply is only 28 bytes. Waiting for 256 bytes would add the
            # serial read timeout to every acknowledgement at high baud rates.
            self.buffer.extend(self.port.read(min(4096, self.port.in_waiting or 1)))
        raise TimeoutError("No valid reply; check upload mode, UART wiring and baud rate")

    def request(self, command, payload=b""):
        self.seq = (self.seq + 1) & 0xFFFFFFFF
        frame = encode(command, self.seq, payload)
        for attempt in range(3):
            if self.port.write(frame) != len(frame):
                raise OSError("Short serial write")
            self.port.flush()
            deadline = time.monotonic() + self.timeout
            try:
                while True:
                    reply, seq, result = self.receive(deadline)
                    if reply != (command | 0x80) or seq != self.seq:
                        continue
                    status, arg, extra = result
                    if status == -74:  # Zephyr EBADMSG: retry a corrupt request frame.
                        break
                    if status:
                        raise RuntimeError(f"Device rejected command {command}: errno={status}, offset={arg}")
                    return arg, extra
            except TimeoutError:
                pass
            print(f"Retry {attempt + 1}/3 for command {command}", file=sys.stderr)
        raise TimeoutError(f"Command {command} failed after 3 attempts; rerun upload from the beginning")


def inspect_file(path):
    size = path.stat().st_size
    if not size or size % 2:
        raise ValueError("PCM must be nonempty and contain complete 16-bit samples (even byte count)")
    crc = 0
    with path.open("rb") as source:
        prefix = source.read(12)
        if prefix.startswith((b"RIFF", b"RF64", b"ID3")) or prefix[4:8] == b"ftyp":
            raise ValueError("Expected raw PCM, not WAV/MP3/MP4; convert with the documented FFmpeg command")
        source.seek(0)
        while chunk := source.read(65536):
            crc = zlib.crc32(chunk, crc)
    return size, crc


def upload(link, path):
    size, crc = inspect_file(path)
    capacity, saved = link.request(HELLO)
    print(f"Flash PCM capacity: {capacity} bytes; stored song: {saved} bytes")
    if size > capacity:
        raise ValueError(f"File is {size} bytes, exceeds {capacity}-byte PCM partition")
    print(f"Upload {path}: {size} bytes, {size / 32000:.2f} s, CRC32=0x{crc:08x}")
    print("Replacing previous song; keep the board powered during transfer")
    # length, CRC, sample rate, channels, bits
    link.request(BEGIN, struct.pack("<IIIHH", size, crc, 16000, 1, 16))
    started = time.monotonic()
    offset = 0
    next_progress = 0
    try:
        with path.open("rb") as source:
            while data := source.read(CHUNK):
                accepted, _ = link.request(DATA, struct.pack("<I", offset) + data)
                offset += len(data)
                if accepted != offset:
                    raise RuntimeError(f"Unexpected device offset {accepted}; expected {offset}")
                if offset >= next_progress or offset == size:
                    print(f"\rWritten and verified: {offset}/{size} ({offset * 100 / size:.1f}%)", end="", flush=True)
                    next_progress = offset + 32768
        received, stored_crc = link.request(END)
        if received != size or stored_crc != crc:
            raise RuntimeError("Final length/CRC mismatch")
    except BaseException:
        try:
            link.request(ABORT)
        except Exception:
            pass
        raise
    print(f"\nUPLOAD PASS: full Flash readback CRC32=0x{stored_crc:08x}, {time.monotonic() - started:.1f} s")
    print("Song metadata committed; data persists across reset. Music playback is a separate step.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="COM5 on Windows; /dev/ttyACM0 or /dev/ttyUSB0 on Linux")
    parser.add_argument("--file", type=Path, help="Raw 16000 Hz signed LE16 mono PCM")
    parser.add_argument("--baud", type=int, default=115200, help="UART baud rate (default: 115200)")
    parser.add_argument("--timeout", type=float, default=10.0, help="Reply timeout in seconds (increase for large files/slow Flash)")
    parser.add_argument("--info", action="store_true", help="Only query capacity and committed song length")
    args = parser.parse_args()
    if not args.info and not args.file:
        parser.error("--file is required unless --info is used")
    if args.timeout <= 0 or args.baud <= 0:
        parser.error("baud and timeout must be positive")
    try:
        import serial
    except ImportError:
        parser.exit(1, "Install pyserial: python -m pip install pyserial\n")
    try:
        with serial.Serial(args.port, args.baud, timeout=0.1, write_timeout=5,
                           rtscts=False, dsrdtr=False, xonxoff=False) as port:
            link = Link(port, args.timeout)
            if args.info:
                capacity, saved = link.request(HELLO)
                print(f"PCM capacity: {capacity} bytes; committed song: {saved} bytes ({saved / 32000:.2f} s)")
            else:
                upload(link, args.file)
    except (OSError, ValueError, RuntimeError, TimeoutError, serial.SerialException) as exc:
        print(f"\nUPLOAD FAILED: {exc}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("\nUpload interrupted; rerun from the beginning", file=sys.stderr)
        return 130
    return 0


if __name__ == "__main__":
    sys.exit(main())
