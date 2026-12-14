# Music player UI font subsets

These generated C assets contain only the Chinese glyphs used by the static
music player page. They derive from Noto Sans CJK SC version 2.004, with
Copyright © 2014–2021 Adobe (http://www.adobe.com/).
The font software and derived subsets are licensed under the SIL Open Font
License 1.1, reproduced in [OFL.txt](OFL.txt). Derived names are
`music_player_font_title`, `music_player_font_song`, and `music_player_font_artist`.

Source project: [notofonts/noto-cjk](https://github.com/notofonts/noto-cjk).

| Source font | SHA-256 |
| --- | --- |
| [NotoSansCJKsc-Regular.otf](https://raw.githubusercontent.com/notofonts/noto-cjk/main/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Regular.otf) | `2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b` |
| [NotoSansCJKsc-Bold.otf](https://raw.githubusercontent.com/notofonts/noto-cjk/main/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Bold.otf) | `b5f0d1a190a7f9b43c310a8850630af12553df32c4c050543f9059732d9b4c0a` |

| Asset | Source | Pixels | Glyphs |
| --- | --- | --- | --- |
| `music_player_font_title.c` | Bold | 15 | 音乐播放器 |
| `music_player_font_song.c` | Bold | 22 | 海岸来信 |
| `music_player_font_artist.c` | Regular | 13 | 南风电台 |

The source OTFs are not bundled. Firmware builds use the generated C files and
need no font downloads, FreeType, Python packages, or Node tools.
The generation script uses the Linux system FreeType library through Python's
standard `ctypes` module (validated with FreeType 2.14.2). It renders grayscale
bitmaps, quantizes them to packed 4 bpp LVGL 8 format, and emits sparse Unicode
maps without kerning. Source font hashes are checked before generation.

To regenerate, place the two checked OTFs in a local directory and run:

```bash
/usr/bin/python3 examples/L-BT05M2A0-N-BADGE/demo/music_player/assets/fonts/generate_fonts.py \
  --font-dir /path/to/source-fonts
```
