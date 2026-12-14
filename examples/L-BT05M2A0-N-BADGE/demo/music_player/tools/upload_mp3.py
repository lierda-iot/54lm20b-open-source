#!/usr/bin/env python3
"""Import one 8 kHz mono MP3 into BADGE external Flash via native USB CDC.
No erasure occurs without BEGIN. First import requires --erase-existing-data.
"""
import argparse
import binascii
from pathlib import Path
import secrets
import struct
import time

MAGIC = b'MMP3'
CAPACITY = 0x400000 - 4096


def inspect_mp3(data):
    """Match firmware's bounded ID3/APE handling and strict frame scan."""
    pos, end = 0, len(data)
    for _ in range(8):
        if end-pos < 10 or data[pos:pos+3] != b'ID3':
            break
        h = data[pos:pos+10]
        if h[3] not in (2, 3, 4) or h[4] == 255 or any(x & 128 for x in h[6:10]):
            raise ValueError('invalid ID3 header')
        size = 10 + sum(h[6+i] << (21-7*i) for i in range(4))
        size += 10 if h[3] == 4 and h[5] & 16 else 0
        if size > end-pos:
            raise ValueError('truncated ID3 tag')
        pos += size
    if end-pos >= 128 and data[end-128:end-125] == b'TAG':
        end -= 128
    if end-pos >= 32 and data[end-32:end-24] == b'APETAGEX':
        size = struct.unpack_from('<I', data, end-20)[0]
        flags = struct.unpack_from('<I', data, end-12)[0]
        if size < 32 or size > end-pos:
            raise ValueError('invalid APE size')
        end -= size
        if flags & 0x80000000:
            if end-pos < 32:
                raise ValueError('truncated APE header')
            end -= 32
    samples = 0
    rates = (0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0)
    while pos < end:
        h = data[pos:pos+4]
        if len(h) < 4 or end-pos < 4:
            raise ValueError('truncated MP3 header')
        if h[0] != 255 or h[1] & 254 != 226 or h[2] & 12 != 8 or h[3] & 192 != 192:
            raise ValueError(f'requires MPEG 2.5 Layer III, 8000 Hz mono (offset {pos})')
        bitrate = rates[h[2] >> 4]
        size = 72000 * bitrate // 8000 + ((h[2] >> 1) & 1)
        if not bitrate or size < 4 or size > end-pos or samples > 8000*3600-576:
            raise ValueError('invalid/truncated frame or duration exceeds one hour')
        pos += size
        samples += 576
    if not samples:
        raise ValueError('no MP3 frames')
    return samples


class Link:
    def __init__(self, port, timeout):
        self.port, self.timeout = port, timeout
        self.seq = secrets.randbits(32)
        self.rx = bytearray()

    def request(self, command, payload=b''):
        self.seq = (self.seq + 1) & 0xffffffff
        header = struct.pack('<BBHI', 1, command, len(payload), self.seq)
        packet = MAGIC + header + payload + struct.pack('<I', binascii.crc32(header+payload))
        for _ in range(3):
            self.port.write(packet)
            self.port.flush()
            deadline = time.monotonic()+(self.timeout if command == 2 else min(self.timeout, 15))
            while time.monotonic() < deadline:
                self.rx.extend(self.port.read(max(1, min(4096, getattr(self.port, 'in_waiting', 1)))))
                while True:
                    start = self.rx.find(MAGIC)
                    if start < 0:
                        self.rx[:] = self.rx[-3:]
                        break
                    del self.rx[:start]
                    if len(self.rx) < 12:
                        break
                    version, op, n, seq = struct.unpack_from('<BBHI', self.rx, 4)
                    if version != 1 or n != 12:
                        del self.rx[0]
                        continue
                    if len(self.rx) < 28:
                        break
                    candidate = bytes(self.rx[:28])
                    if binascii.crc32(candidate[4:24]) != struct.unpack_from('<I', candidate, 24)[0]:
                        del self.rx[0]
                        continue
                    del self.rx[:28]
                    if seq == self.seq and op == command | 128:
                        status, arg, extra = struct.unpack_from('<iII', candidate, 12)
                        if status:
                            suffix = ' (first import requires --erase-existing-data)' if status == -13 else ''
                            raise RuntimeError(f'device command={command} failed: {status}{suffix}')
                        return arg, extra
        raise TimeoutError(f'no response to command={command}; check CON1 USB/DTR and close serial monitor')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', required=True, help='native USB CDC, e.g. /dev/ttyACM0')
    parser.add_argument('--file', type=Path)
    parser.add_argument('--info', action='store_true', help='read-only storage status')
    parser.add_argument('--erase-existing-data', action='store_true',
                        help='CONFIRM clearing all 4 MiB, including every old recording')
    parser.add_argument('--play', action='store_true', help='start playback after import, or play existing song')
    parser.add_argument('--stop', action='store_true')
    parser.add_argument('--timeout', type=float, default=300, help='per-command seconds, permits full-chip erase')
    args = parser.parse_args()
    if not (args.file or args.info or args.play or args.stop):
        parser.error('select --file, --info, --play or --stop')
    if args.erase_existing_data and not args.file:
        parser.error('--erase-existing-data requires --file')
    data = None
    if args.file:
        data = args.file.read_bytes()
        if not 0 < len(data) <= CAPACITY:
            parser.error(f'MP3 must fit in {CAPACITY} bytes; run prepare_song.py first')
        try:
            samples = inspect_mp3(data)
        except ValueError as error:
            parser.error(str(error))
        print(f'MP3: {len(data)} bytes, 8000 Hz mono, {samples/8000:.3f} s')
    try:
        import serial
    except ImportError:
        parser.error('pyserial is required in the Python environment running this tool')
    with serial.Serial(args.port, 115200, timeout=0.1, write_timeout=5) as port:
        port.dtr = True
        time.sleep(1.0)
        link = Link(port, args.timeout)
        capacity, flags = link.request(1)
        print(f'Flash capacity={capacity}, music_owned={bool(flags&1)}, committed={bool(flags&2)}')
        if data is not None:
            if len(data) > capacity:
                raise RuntimeError('MP3 exceeds device capacity')
            if args.erase_existing_data:
                print('CONFIRMED: erasing ALL 4 MiB of external Flash, including old recordings.')
            elif not flags & 1:
                raise RuntimeError('Foreign/empty Flash: rerun with --erase-existing-data to confirm clearing it')
            link.request(2, struct.pack('<IIII', len(data), binascii.crc32(data), samples,
                                        int(args.erase_existing_data)))
            try:
                for offset in range(0, len(data), 512):
                    end = min(offset+512,len(data))
                    cursor, _ = link.request(3, struct.pack('<I',offset)+data[offset:end])
                    if cursor != end:
                        raise RuntimeError(f'unexpected device write cursor {cursor}')
                    if offset % (512*100) == 0 or end == len(data):
                        print(f'\rImport {end}/{len(data)} ({end*100//len(data)}%)', end='', flush=True)
                link.request(4)
                print('\nReadback CRC and frame scan passed; song committed.')
            except BaseException:
                try:
                    link.request(5)
                except Exception:
                    pass
                raise
        if args.stop:
            link.request(7)
        elif args.play:
            link.request(6)


if __name__ == '__main__':
    main()
