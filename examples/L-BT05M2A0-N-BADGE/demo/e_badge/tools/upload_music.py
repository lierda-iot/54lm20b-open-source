#!/usr/bin/env python3
"""Import MP3 into e_badge's 1 MiB music partition; album and recordings are preserved."""
import argparse,binascii,runpy,struct,time
from pathlib import Path
from upload_images import Link
inspect_mp3=runpy.run_path(str(Path(__file__).resolve().parents[2]/'music_player/tools/upload_mp3.py'))['inspect_mp3']
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--port',required=True);ap.add_argument('--file',type=Path)
    ap.add_argument('--info',action='store_true');ap.add_argument('--play',action='store_true');ap.add_argument('--stop',action='store_true')
    ap.add_argument('--erase-existing-data',action='store_true',help='CONFIRM replacing only music region 0x100000..0x1fffff')
    ap.add_argument('--erase-legacy-recordings',action='store_true',help='ADDITIONAL CONFIRMATION: remove old recordings within music region')
    ap.add_argument('--timeout',type=float,default=300)
    args=ap.parse_args()
    if not (args.info or args.file or args.play or args.stop):ap.error('select --info, --file, --play or --stop')
    if args.erase_existing_data and not args.file:ap.error('--erase-existing-data requires --file')
    if args.erase_legacy_recordings and not args.erase_existing_data:ap.error('--erase-legacy-recordings requires --erase-existing-data')
    try:
        data=args.file.read_bytes() if args.file else None
        samples=inspect_mp3(data) if data is not None else 0
        if data is not None and len(data)>0x100000-4096:raise ValueError('MP3 exceeds the 1 MiB music partition')
    except (ValueError,OSError) as e:ap.error(str(e))
    try:import serial
    except ImportError:ap.error('pyserial is required; use the SDK virtual environment')
    try:
        with serial.Serial(args.port,115200,timeout=0.1,write_timeout=5) as port:
            port.dtr=True;time.sleep(0.3);link=Link(port,args.timeout)
            capacity,flags=link.request(1)
            print(f'Music capacity={capacity}, owned={bool(flags&1)}, committed={bool(flags&2)}')
            if args.stop:link.request(7)
            if data is not None:
                if len(data)>capacity:raise ValueError('MP3 exceeds device-reported capacity')
                if args.erase_existing_data:print('CONFIRMED: replace only music region 0x100000..0x1fffff')
                flags=(1 if args.erase_existing_data else 0)|(2 if args.erase_legacy_recordings else 0)
                begun=False
                try:
                    link.request(2,struct.pack('<IIII',len(data),binascii.crc32(data),samples,flags));begun=True
                    for offset in range(0,len(data),512):
                        block=data[offset:offset+512]
                        cursor,_=link.request(3,struct.pack('<I',offset)+block)
                        if cursor!=offset+len(block):raise RuntimeError('device cursor mismatch')
                    link.request(4);begun=False;print('Music import complete')
                finally:
                    if begun:
                        try:link.request(5)
                        except Exception:pass
            if args.play:link.request(6)
    except (OSError,ValueError,RuntimeError,TimeoutError) as e:ap.exit(1,f'error: {e}\n')
if __name__=='__main__':main()
