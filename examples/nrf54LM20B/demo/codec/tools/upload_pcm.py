#!/usr/bin/env python3
"""Upload 16 kHz mono PCM or MP3 to the codec demo's external Flash."""
import argparse
import secrets
import struct
import sys
import time
import zlib
from pathlib import Path

MAGIC = b"LPCM"
HELLO, BEGIN, DATA, END, ABORT = range(1, 6)
CAPS, BEGIN_AUDIO = 6, 7
CHUNK = 512


class DeviceError(RuntimeError):
    def __init__(self, command, status, offset):
        self.status = status
        super().__init__(f"Device rejected command {command}: errno={status}, offset={offset}")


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
                        raise DeviceError(command, status, arg)
                    return arg, extra
            except TimeoutError:
                pass
            print(f"Retry {attempt + 1}/3 for command {command}", file=sys.stderr)
        raise TimeoutError(f"Command {command} failed after 3 attempts; rerun upload from the beginning")


def mp3_parameters(source, size):
    """Check two adjacent MPEG Layer III headers before any Flash erase.

    This is a format check, not a full decode; the device checks every frame.
    Skip ID3 without loading a potentially large embedded cover image.
    """
    offset = 0
    for _ in range(8):
        source.seek(offset)
        h = source.read(10)
        if not h.startswith(b"ID3"):
            break
        if len(h) != 10 or h[3] not in (2, 3, 4) or any(x & 0x80 for x in h[6:10]):
            raise ValueError("Invalid ID3v2 header")
        offset += 10 + (h[6] << 21 | h[7] << 14 | h[8] << 7 | h[9])
        if h[3] == 4 and h[5] & 0x10:
            offset += 10
        if offset >= size:
            raise ValueError("ID3 tag exceeds MP3 file size")
    source.seek(offset)
    data = source.read(8192)

    def header(pos):
        if pos + 4 > len(data):
            return None
        h = int.from_bytes(data[pos:pos + 4], "big")
        version, layer = (h >> 19) & 3, (h >> 17) & 3
        bitrate, rate = (h >> 12) & 15, (h >> 10) & 3
        if h >> 21 != 0x7FF or version == 1 or layer != 1 or bitrate in (0, 15) or rate == 3:
            return None
        hz = (44100, 48000, 32000)[rate] // {3: 1, 2: 2, 0: 4}[version]
        kbps = ((0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320)
                if version == 3 else (0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160))[bitrate]
        channels = 1 if ((h >> 6) & 3) == 3 else 2
        frame_bytes = (144000 if version == 3 else 72000) * kbps // hz + ((h >> 9) & 1)
        return hz, channels, frame_bytes

    for pos in range(min(4096, len(data))):
        first = header(pos)
        if first:
            second = header(pos + first[2])
            if second and second[:2] == first[:2]:
                if first[:2] != (16000, 1):
                    raise ValueError(f"MP3 is {first[0]} Hz/{first[1]} channels; convert to 16000 Hz mono first")
                return
    raise ValueError("No supported MP3 frame pair found; expected 16000 Hz mono Layer III")


def inspect_file(path, audio_format="pcm"):
    size = path.stat().st_size
    if not size or (audio_format == "pcm" and size % 2):
        raise ValueError("PCM must be nonempty and contain complete 16-bit samples (even byte count)")
    crc = 0
    with path.open("rb") as source:
        prefix = source.read(12)
        if audio_format == "mp3":
            mp3_parameters(source, size)
        elif prefix.startswith((b"RIFF", b"RF64", b"ID3")) or prefix[4:8] == b"ftyp" or path.suffix.lower() == ".mp3":
            raise ValueError("Expected raw PCM, not WAV/MP3/MP4; convert with the documented FFmpeg command")
        source.seek(0)
        while chunk := source.read(65536):
            crc = zlib.crc32(chunk, crc)
    return size, crc


def upload(link, path, audio_format="pcm"):
    size, crc = inspect_file(path, audio_format)
    capacity, saved = link.request(HELLO)
    print(f"Flash audio capacity: {capacity} bytes; stored song: {saved} bytes")
    if size > capacity:
        raise ValueError(f"File is {size} bytes, exceeds {capacity}-byte audio partition")
    if audio_format == "mp3":
        try:
            formats, version = link.request(CAPS)
        except DeviceError as exc:
            if exc.status in (-134, -95):
                raise ValueError("Firmware has no MP3 support; flash the new upload firmware first") from exc
            raise
        if not formats & 2 or version < 2:
            raise ValueError("Firmware does not support MP3 metadata; previous song preserved")
    duration = f", {size / 32000:.2f} s" if audio_format == "pcm" else ", MP3 compressed bytes"
    print(f"Upload {path}: {size} bytes{duration}, CRC32=0x{crc:08x}")
    print("Replacing previous song; keep the board powered during transfer")
    # length, CRC, sample rate, channels, bits
    if audio_format == "mp3":
        link.request(BEGIN_AUDIO, struct.pack("<IIIIHH", size, crc, 1, 16000, 1, 16))
    else:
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
    parser.add_argument("--file", type=Path, help="16000 Hz mono raw LE16 PCM or MP3")
    parser.add_argument("--format", choices=("pcm", "mp3"), default="pcm", help="File encoding (default: pcm)")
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
                print(f"Audio capacity: {capacity} bytes; committed song: {saved} bytes")
            else:
                upload(link, args.file, args.format)
    except (OSError, ValueError, RuntimeError, TimeoutError, serial.SerialException) as exc:
        print(f"\nUPLOAD FAILED: {exc}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("\nUpload interrupted; rerun from the beginning", file=sys.stderr)
        return 130
    return 0


if __name__ == "__main__":
    sys.exit(main())
