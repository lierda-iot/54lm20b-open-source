#!/usr/bin/env python3
"""Create the local 8 kHz mono MP3 used by the validated ES8375 clock row."""
import argparse
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('--output', type=Path, default=Path(__file__).resolve().parents[5] /
                        'gccout/badge_music_player/media/always_online_8k.mp3')
    args = parser.parse_args()
    if not args.source.is_file():
        parser.error('source file does not exist')
    if args.source.resolve() == args.output.resolve():
        parser.error('output must differ from source')
    args.output.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(['ffmpeg', '-hide_banner', '-loglevel', 'error', '-y', '-i',
                    str(args.source), '-map', '0:a:0', '-vn', '-map_metadata', '-1',
                    '-ac', '1', '-ar', '8000', '-codec:a', 'libmp3lame', '-b:a', '32k',
                    '-write_xing', '0', '-id3v2_version', '0', str(args.output)], check=True)
    print(f'{args.output} ({args.output.stat().st_size} bytes)')


if __name__ == '__main__':
    main()
