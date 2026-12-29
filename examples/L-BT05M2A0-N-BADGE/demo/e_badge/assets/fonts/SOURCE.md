# 电子吧唧菜单字体

开机页使用同一 Noto Sans CJK SC Bold 源文件生成的两个子集，`e_badge_font_logo.c` 包含 32 像素的「Lierda Ai」，`e_badge_font_boot.c` 包含 16 像素的「正在唤醒电子吧唧...」。

`e_badge_font_menu.c` 为 Noto Sans CJK SC Bold 2.004 的 24 像素子集，包含以下菜单文字所需字形：

`相册`、`录音`、`G-sensor`、`GNSS`、`设置`、`AI Robot`、`探索更多`、`音乐`、`碰一碰加好友`及其状态提示，
以及设置页中的 `显示与亮度`、`屏幕亮度`、`☀`、`字号设置`、`白天`、`黑夜`、`待开放`、`电池` 和电池详情页的字段、阶段及故障码。

`e_badge_font_recorder.c` 为同一源字体的 18 像素子集，用于录音、历史列表和删除确认弹窗。
生成脚本从 `src/e_badge_recorder.c` 的字符串读取所需中文，并补充数字、时间和错误码标点，避免漏字。

`e_badge_font_music.c` 为 18 像素音乐页子集，同样从 `src/e_badge_music.c` 提取中文并补充英文曲名、数字及标点。

`e_badge_font_album.c` 为 18 像素相册页子集，从 `src/e_badge_album.c` 提取中文并补充格式、数字及错误码字符。

`e_badge_font_gsensor.c` 为同一源字体的 20 像素子集，包含 X、Y、角度、校准和传感器状态所需字形。

`e_badge_font_gnss.c` 为同一源字体的 22 像素子集，包含定位状态、方向、数字和度分秒符号。

源字体 Copyright © 2014–2021 Adobe，许可为 SIL Open Font License 1.1，完整许可保留于
[OFL.txt](OFL.txt)。

源文件：[NotoSansCJKsc-Bold.otf](https://github.com/notofonts/noto-cjk/blob/main/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Bold.otf)。
SHA-256：`b5f0d1a190a7f9b43c310a8850630af12553df32c4c050543f9059732d9b4c0a`。
源 OTF 不随项目分发，固件直接编译生成的 C 文件。

`generate_fonts.py` 复用已有例程的 FreeType ctypes 转换方法，使用 Python 标准库和系统 FreeType，
无 pip/npm 依赖；运行前校验源字体 SHA-256，输出 LVGL 8 的 4 bpp 位图及 Unicode 映射。

```bash
/usr/bin/python3 examples/L-BT05M2A0-N-BADGE/demo/e_badge/assets/fonts/generate_fonts.py \
  --font-dir /path/to/source-fonts
```
