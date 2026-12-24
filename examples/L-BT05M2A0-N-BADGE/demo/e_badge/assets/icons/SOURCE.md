# v3 图标来源与转换

用户提供目录：`E:\20B_Badge\菜单\v3`，WSL 对应 `/mnt/e/20B_Badge/菜单/v3`。
该目录替代此前的 `菜单\badge_res\v3`，新增了 `08-music.svg`。
原始 SVG 来自用户提供的素材，本例程保留图形内容，不另行声明素材许可。

本例程只复制当前界面使用的图标：

| 编号/名称 | 用途 |
| --- | --- |
| `01-album` | 相册 |
| `02-recorder` | 录音 |
| `03-gsensor` | G-sensor |
| `04-gnss` | GNSS |
| `05-settings` | 设置 |
| `06-ai-robot` | AI Robot |
| `07-explore` | 探索更多 |
| `08-music` | 音乐 |
| `09-bump-friend` | 碰一碰加好友 |
| `friend-searching`、`friend-bump` | 搜索和连接状态，112×112 |
| `friend-success` | 好友收发页顶部图标，64×64 |
| `nav-left` | 上一项和占位页返回 |
| `nav-right` | 下一项 |
| `sys-battery-0`、`sys-battery-1`、`sys-battery-2`、`sys-battery` | 空电池、绿色一格至三格 |
| `sys-battery-yellow` | 11%～20% 黄色一格 |
| `sys-battery-charging` | 预充、恒流及恒压充电 |
| `sys-battery-low` | 菜单电量及其他页面的低电量提醒 |

电池图标基于 `E:\open_sdk\icons\v3\svg` 下白天与夜间主题的 `ui` 目录，按电量分档调整格数及填充色。

另外复制 v3 的 `rec-hold`、`rec-waveform`、`rec-history`、`rec-delete`、`media-play`、`media-pause`，
用于录音、历史、删除和播放/暂停。两套主题各含 31 个 SVG，碰一碰素材来自 `E:\open_sdk\icons\v3\v3\svg`。
音乐页另外使用 `music-prev`、`music-next`、`music-loop`，以及由同一 `08-music.svg` 生成的
`music-disc`（112×112）显示资源。其他 UI 控制图标仍渲染为 48×48。
应用图标由 64×64 矢量画布渲染为 144×144，箭头由 48×48 渲染为 48×48。

`generate_icons.py` 使用电脑端系统 librsvg、Cairo 和 GObject，通过 Python 标准库 ctypes 调用，
不安装 Python 包、不下载依赖。输出 `e_badge_icons_day.c`、`e_badge_icons_night.c` 和 `e_badge_icons.h`。
生成数据使用无损的逐行 RLE（游程编码），每个游程记录重复次数、RGB565 小端双字节和
8 位透明度。像素仍是原来的 RGB565+A8，未调整尺寸、量化颜色或减少透明度精度。
Cairo 预乘透明度在压缩前还原为 LVGL 所需的直通颜色，要求 `LV_COLOR_16_SWAP=0`。

加入碰一碰资源后，62 张图标由原始 **1669632 字节**压缩到 **333444 字节**，两套主题一起保存在 MCU 程序 Flash 中。
图标描述符为 `LV_IMG_CF_RAW_ALPHA`，由本例程 [e_badge_image.c](../../src/e_badge_image.c) 注册的
LVGL 8 图片解码器识别。解码器按需输出 RGB565+A8 行数据，最大一行 432 字节，复用 LVGL 行缓冲，
不为整张图分配解压缓存。背景透明、图标边缘、按下透明度和滑动裁剪均保留。
设备端只有一个小型 C 解码器，不引入第三方压缩库；电脑端生成依赖仍是 Python 标准库及
系统 librsvg、Cairo、GObject，正常固件编译不需要这些电脑端渲染库。

图标通过 `e_badge_icons_day` / `e_badge_icons_night` 两张索引表和 `enum e_badge_icon_id` 引用，
主题切换方式不变。生成脚本对每行执行压缩/解压字节比对，生成后又通过 C 解码器逐像素检查了
原菜单 20 张图标及裁剪读取。原菜单两种开机主题共 78 个界面场景的渲染 CRC 与压缩前一致。
新增录音图标同样经过生成时逐行压缩回读检查，并在真实 LVGL 主机测试中渲染两套主题。

### EBR1 数据格式

| 字节范围 | 内容 |
| --- | --- |
| `0..3` | `EBR1` 格式标记 |
| `4..5`、`6..7` | 小端 16 位宽度、高度 |
| `8..11` | 小端 32 位总长度 |
| `12..` | `height+1` 个小端 32 位行偏移，均相对数据起点 |
| 行数据 | 每 4 字节一个游程：重复次数（1～255）、RGB565 低字节、高字节、透明度 |

每个游程都限制在当前行内，最后一个行偏移指向数据末尾。
解码器检查尺寸、长度、行偏移和游程像素总数，拒绝不完整或越界的数据。
此解码器适配当前最大 144×144 的图标及现有平移/透明度绘制；图标由电脑按目标尺寸渲染，
当前界面不依赖设备端图片旋转或缩放。

在仓库根目录重新生成：

```bash
/usr/bin/python3 examples/L-BT05M2A0-N-BADGE/demo/e_badge/assets/icons/generate_icons.py
# 同时导出 PNG，便于检查原图渲染；输出留在 gccout 下
/usr/bin/python3 examples/L-BT05M2A0-N-BADGE/demo/e_badge/assets/icons/generate_icons.py \
  --preview-dir gccout/e_badge/asset_preview
```
