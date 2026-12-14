# BADGE 音乐播放器界面

例程位置：`examples/L-BT05M2A0-N-BADGE/demo/music_player`。
当前阶段仅实现参考图的 360×360 静态界面布局：

- 深色点阵背景、圆形面板和细边框。
- 顶部“音乐播放器”，110×110 圆角封面区域，封面内容留空。
- 示例歌名“海岸来信”、歌手“南风电台”。
- 静态时间 `0:42 / 3:34`，进度对应 42 / 214，带绿色圆点。
- 上一首、居中的大播放按钮和下一首三个圆形控件。

封面不绘制默认图片或装饰图案。文字、时间和进度均为参考图的固定展示值，
按钮和进度条没有操作回调，时间也不自动推进；本阶段不注册触摸输入。
后续阶段再按需求接入 Flash 中的 MP3、libmad 解码、ID3 封面/歌名/歌手、
音频时长与播放进度更新。本次没有启用 Codec、Flash 存储或 libmad。

## 编译和下载

在仓库根目录执行：

```bash
./examples/L-BT05M2A0-N-BADGE/demo/music_player/build.sh
./examples/L-BT05M2A0-N-BADGE/demo/music_player/download.sh --dry-run
# 确认连接目标板后烧录：
./examples/L-BT05M2A0-N-BADGE/demo/music_player/download.sh
```

默认 NCS v3.4.0，板型 `nrf54lm20dk/nrf54lm20b/cpuapp`。
复用 `tools/build/environment.sh`，可通过 `VENV_DIR`、`NCS_BASE`、`TOOLCHAIN_BASE`、
`BUILD_DIR` 和 `BOARD` 覆盖本地依赖/输出。默认 HEX：
`gccout/badge_music_player/v3.4.0/build/zephyr/zephyr.hex`。
显示、背光和 nPM1300 BUCK2 供电复用 [BADGE LCD 板级代码](../lcd/src/lcd_board.c)，
使用 GC9B72、360×360、32 MHz sQSPI、30% 背光。CPU RAM 避开 FLPR sQSPI 保留区。

## 验证

已通过 NCS v3.4.0 目标全新编译和下载 `--dry-run`。
当前链接占用 FLASH 318796 字节，RAM 184192 / 507904 字节（36.27%）。
本次未烧录；实板颜色、亮度和物理显示效果需上板确认。

## 代码位置

| 文件 | 用途 |
| --- | --- |
| [music_player_ui.c](src/music_player_ui.c) | 页面布局、配色、静态文字、进度条及控制图标 |
| [music_player.c](src/music_player.c) | 显示初始化、加载页面及 LVGL 调度 |
| [music_player_display.c](src/lvgl_port/music_player_display.c) | LVGL RGB565 到现有 LCD API 的显示适配 |
| [assets/fonts](assets/fonts/SOURCE.md) | 中文字形来源、许可及再生成方法 |
