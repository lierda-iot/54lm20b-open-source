#!/usr/bin/env python3
"""Import PNG/GIF files into e_badge's dedicated 2 MiB album partition.
Requires pyserial only for USB operations. No erasure without explicit consent.
"""
import argparse
import binascii
from pathlib import Path
import secrets
import struct
import time

MAGIC = b'MMP3'
INFO, BEGIN, DATA, END, ABORT = range(32, 37)
LAYOUT = 37
SUPPORTS_EBD1 = 8
ALBUM_OFFSET, ALBUM_BYTES = 0x200000, 0x200000
CAPACITY = ALBUM_BYTES - 4096
MAX_FILES, MAX_SOURCE, MAX_GIF_SOURCE = 16, 512, 360

def image_format(data):
    if data.startswith(b'\x89PNG\r\n\x1a\n'):
        if len(data) < 33 or data[12:16] != b'IHDR' or struct.unpack_from('>I',data,8)[0] != 13:
            raise ValueError('invalid PNG header')
        width,height=struct.unpack_from('>II',data,16)
        kind=1
        pos=8
        while pos+12 <= len(data):
            n=struct.unpack_from('>I',data,pos)[0]
            if n > len(data)-pos-12:
                raise ValueError('truncated PNG chunk')
            tag=data[pos+4:pos+8]
            if tag==b'acTL': raise ValueError('APNG is not supported; use static PNG or GIF')
            if tag==b'IDAT': break
            pos+=n+12
    elif data[:6] in (b'GIF87a',b'GIF89a'):
        if len(data)<13: raise ValueError('truncated GIF header')
        width,height=struct.unpack_from('<HH',data,6)
        kind=2
    else:
        raise ValueError('expected PNG or GIF file signature')
    limit=MAX_GIF_SOURCE if kind==2 else MAX_SOURCE
    if not 0<width<=limit or not 0<height<=limit:
        raise ValueError(f'source {width}x{height} exceeds {limit}x{limit}; resize before import')
    return kind,width,height

def build_bundle(paths, gif_lz4=False, report=print):
    if not 1<=len(paths)<=MAX_FILES: raise ValueError(f'select 1..{MAX_FILES} images')
    index=bytearray()
    payload=bytearray()
    start=32+64*len(paths)
    for path in paths:
        data=Path(path).read_bytes()
        kind,w,h=image_format(data)
        while (start+len(payload))%4: payload.append(0)
        offset=start+len(payload)
        if gif_lz4 and kind == 2:
            if __package__:
                from .album_delta import encode_gif
            else:
                from album_delta import encode_gif
            original_size = len(data)
            data = encode_gif(data, CAPACITY - offset)
            kind = 3
            report(f'{path}: {w}x{h}, GIF {original_size} bytes -> EBD1 {len(data)} bytes')
        name=Path(path).name.encode('utf-8')[:47].decode('utf-8','ignore').encode('utf-8')
        if not name or any(c<32 for c in name): raise ValueError('invalid image filename')
        index+=struct.pack('<IIIHH48s',offset,len(data),binascii.crc32(data),kind,0,name)
        payload+=data
    total=start+len(payload)
    if total>CAPACITY: raise ValueError(f'album pack {total} bytes exceeds capacity {CAPACITY}')
    header=struct.pack('<4sIIIIIII',b'EBAL',1,len(paths),total,0,0,0,0)
    header=header[:28]+struct.pack('<I',binascii.crc32(header[:28]))
    return header+index+payload

class DeviceError(RuntimeError):
    def __init__(self,command,code,hint):
        self.command,self.code=command,code
        super().__init__(f'command={command} failed: {code} ({hint})')

class Link:
    def __init__(self,port,timeout):
        self.port,self.timeout,self.seq,self.rx=port,timeout,secrets.randbits(32),bytearray()
    def request(self,op,payload=b''):
        self.seq=(self.seq+1)&0xffffffff
        body=struct.pack('<BBHI',1,op,len(payload),self.seq)+payload
        packet=MAGIC+body+struct.pack('<I',binascii.crc32(body))
        for _ in range(3):
            self.port.write(packet);self.port.flush()
            deadline=time.monotonic()+(self.timeout if op in (BEGIN,2) else min(self.timeout,30))
            while time.monotonic()<deadline:
                self.rx.extend(self.port.read(max(1,min(4096,self.port.in_waiting))))
                while True:
                    pos=self.rx.find(MAGIC)
                    if pos<0:
                        self.rx[:]=self.rx[-3:];break
                    del self.rx[:pos]
                    if len(self.rx)<12:break
                    version,command,n,seq=struct.unpack_from('<BBHI',self.rx,4)
                    if version!=1 or n!=12:
                        del self.rx[0];continue
                    if len(self.rx)<28:break
                    p=bytes(self.rx[:28])
                    if binascii.crc32(p[4:24])!=struct.unpack_from('<I',p,24)[0]:
                        del self.rx[0];continue
                    del self.rx[:28]
                    if seq==self.seq and command==(op|128):
                        result,arg,extra=struct.unpack_from('<iII',p,12)
                        if result:
                            hints={-13:'requires --erase-existing-data',-16:'leave album and stop audio first',
                                   -17:'legacy music/recordings overlap album; preserve them or explicitly add --erase-legacy-data',
                                   -19:'album Flash unavailable',-74:'corrupted or unsupported resource pack'}
                            raise DeviceError(op,result,hints.get(result,'device error'))
                        return arg,extra
        raise TimeoutError(f'no response to command={op}; use CON1 USB/DTR and close serial monitor')

def query_layout(link):
    try:return link.request(LAYOUT)
    except DeviceError as error:
        # Zephyr/picolibc and Linux use different ENOTSUP numbers.
        if error.code in (-134,-95,-38):return None
        raise

def validate_target(capacity,layout,flags=0,requires_ebd1=False):
    if requires_ebd1 and not flags & SUPPORTS_EBD1:
        raise ValueError('firmware lacks EBD1 support; update firmware or omit --gif-lz4. No erase sent')
    if capacity!=CAPACITY:
        raise ValueError(f'device reports album capacity={capacity}; this tool requires {CAPACITY} '
                         '(2 MiB layout). Reopen and program the latest HEX, then reset the board; '
                         'no Flash erase command was sent')
    if layout is not None and layout!=(ALBUM_OFFSET,ALBUM_BYTES):
        raise ValueError(f'device album layout={layout}; expected offset=0x{ALBUM_OFFSET:x}, '
                         f'bytes={ALBUM_BYTES}; no Flash erase command was sent')

def bundle_requires_ebd1(bundle):
    count = struct.unpack_from('<I', bundle, 8)[0]
    return any(struct.unpack_from('<H', bundle, 32 + i * 64 + 12)[0] == 3
               for i in range(count))


def transfer(link, begin, payload, flags, *, samples=None, progress=None):
    """Both protocols use adjacent BEGIN/DATA/END/ABORT commands and 512-byte writes."""
    header = [len(payload), binascii.crc32(payload)]
    if samples is not None:
        header.append(samples)
    header.append(flags)
    link.request(begin, struct.pack('<' + 'I' * len(header), *header))
    committed = False
    try:
        for offset in range(0, len(payload), 512):
            block = payload[offset:offset + 512]
            cursor, _ = link.request(begin + 1, struct.pack('<I', offset) + block)
            if cursor != offset + len(block):
                raise RuntimeError('device cursor mismatch')
            if progress:
                progress(cursor, len(payload))
        link.request(begin + 2)
        committed = True
    finally:
        if not committed:
            try:
                link.request(begin + 3)
            except Exception:
                pass  # Preserve the original failure if the device disconnected.


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--port',help='CON1 USB CDC, e.g. /dev/ttyACM0')
    ap.add_argument('--list-ports',action='store_true')
    ap.add_argument('--files',nargs='+',type=Path)
    ap.add_argument('--gif-lz4', action='store_true',
                    help='convert GIFs to RGB565 delta strips with LZ4 (requires Pillow and lz4)')
    ap.add_argument('--info',action='store_true')
    ap.add_argument('--erase-existing-data',action='store_true',help='CONFIRM replacing ONLY the 2 MiB album partition')
    ap.add_argument('--erase-legacy-data',action='store_true',help='ADDITIONAL CONFIRMATION: allow replacing old audio overlapping the album region')
    ap.add_argument('--pack-only',type=Path,help='write a resource pack locally without opening USB')
    ap.add_argument('--timeout',type=float,default=300)
    args=ap.parse_args()
    if args.erase_legacy_data and not args.erase_existing_data:ap.error('--erase-legacy-data requires --erase-existing-data')
    if args.erase_existing_data and not args.files:ap.error('--erase-existing-data requires --files')
    try:bundle=build_bundle(args.files, args.gif_lz4) if args.files else None
    except (ValueError,OSError) as e:ap.error(str(e))
    if args.pack_only:
        if bundle is None:ap.error('--pack-only requires --files')
        args.pack_only.write_bytes(bundle)
        print(f'Pack: {len(args.files)} files, {len(bundle)} / {CAPACITY} bytes')
        return
    try:
        import serial
        from serial.tools import list_ports
    except ImportError:ap.error('pyserial is required in this Python environment; use the SDK virtual environment')
    if args.list_ports:
        for p in list_ports.comports():print(f'{p.device}: {p.vid or 0:04x}:{p.pid or 0:04x} {p.description}')
        return
    if not args.port or not (args.info or bundle):ap.error('select --port with --info or --files')
    if bundle and not args.erase_existing_data:ap.error('import replaces the album; add --erase-existing-data to confirm')
    try:
        with serial.Serial(args.port,115200,timeout=0.1,write_timeout=5) as port:
            port.dtr=True;time.sleep(0.3)
            link=Link(port,args.timeout)
            capacity,flags=link.request(INFO)
            print(f'RGB565 delta/LZ4 (EBD1): {bool(flags & SUPPORTS_EBD1)}')
            print(f'Album capacity={capacity}, files={flags>>8}, owned={bool(flags&1)}, committed={bool(flags&2)}, legacy_overlap={bool(flags&4)}')
            layout=query_layout(link)
            if layout is None:
                print('Firmware album layout query: unsupported (older firmware)')
            else:
                print(f'Firmware album layout: offset=0x{layout[0]:06x}, bytes={layout[1]}')
            if capacity!=CAPACITY:
                print(f'Firmware/tool mismatch: expected album capacity={CAPACITY} (2 MiB layout)')
            if bundle:
                validate_target(capacity, layout, flags, bundle_requires_ebd1(bundle))
                if len(bundle)>capacity:raise ValueError(f'pack {len(bundle)} bytes exceeds device capacity {capacity}')
                print('CONFIRMED: replace album partition 0x200000..0x3fffff only; leave the album screen first.')

                def report(cursor, total):
                    if cursor % 16384 == 0:
                        print(f'\rImport: {100*cursor//total}%', end='', flush=True)

                transfer(link, BEGIN, bundle, 3 if args.erase_legacy_data else 1, progress=report)
                print(f'\rImport complete: {len(args.files)} PNG/GIF files, {len(bundle)} bytes. Open Album on the badge.')
    except (OSError,ValueError,RuntimeError,TimeoutError) as e:ap.exit(1,f'error: {e}\n')
if __name__=='__main__':main()
