# Recorder UI font subsets

The generated C assets contain only the glyphs required by this page, derived
from Noto Sans CJK SC version 2.004 (Regular and Bold).

Copyright © 2014–2021 Adobe (http://www.adobe.com/).
The source font software and these derived bitmap subsets are licensed under
the SIL Open Font License 1.1, reproduced in [OFL.txt](OFL.txt).
The derived fonts are named `audio_recorder_font_*`.

Source project: [notofonts/noto-cjk](https://github.com/notofonts/noto-cjk).
Source files fetched for this baseline:

| File | SHA-256 |
| --- | --- |
| [NotoSansCJKsc-Regular.otf](https://raw.githubusercontent.com/notofonts/noto-cjk/main/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Regular.otf) | `2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b` |
| [NotoSansCJKsc-Bold.otf](https://raw.githubusercontent.com/notofonts/noto-cjk/main/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Bold.otf) | `b5f0d1a190a7f9b43c310a8850630af12553df32c4c050543f9059732d9b4c0a` |

The source OTFs are not bundled. Building the demo uses the committed generated
C files and requires no font downloads, Python packages or Node tools.

Generation uses `lv_font_conv` 1.5.3, LVGL format, 4 bits per pixel, uncompressed,
without kerning:

| Output | Source | Size | Glyphs |
| --- | --- | --- | --- |
| `audio_recorder_font_title.c` | Bold | 26 px | 录音机历史 |
| `audio_recorder_font_body.c` | Regular | 14 px | 主页面/历史列表中文、数字、空格、冒号和负号（完整字符表见 generate_fonts.py） |
| `audio_recorder_font_time.c` | Bold | 44 px | 0123456789: |
| `audio_recorder_font_button.c` | Bold | 20 px | StartopRetry |

To regenerate, put the two checked OTFs in a local directory, install that exact
converter version outside the repository, then run from the repository root:

```bash
python3 examples/L-BT05M2A0-N-BADGE/demo/audio_recorder/assets/fonts/generate_fonts.py \
  --font-dir /path/to/source-fonts --converter /path/to/lv_font_conv
```
