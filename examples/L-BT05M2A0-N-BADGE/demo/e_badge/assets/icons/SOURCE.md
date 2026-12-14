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
| `nav-left` | 上一项和占位页返回 |
| `nav-right` | 下一项 |

`svg/day/`、`svg/night/` 各包含上述 10 个 SVG。
应用图标由 64×64 矢量画布渲染为 144×144，箭头由 48×48 渲染为 48×48。

`generate_icons.py` 使用电脑端系统 librsvg、Cairo 和 GObject，通过 Python 标准库 ctypes 调用，
不安装 Python 包、不下载依赖。输出 `e_badge_icons_day.c`、`e_badge_icons_night.c` 和 `e_badge_icons.h`。
生成数据为 LVGL 8 `LV_IMG_CF_TRUE_COLOR_ALPHA`：RGB565 小端双字节加独立 8 位透明度。
转换时将 Cairo 预乘透明度还原为 LVGL 所需的直通颜色；要求 `LV_COLOR_16_SWAP=0`。
每套位图共 511488 字节，两套位图总计 1022976 字节，均保存在 MCU 程序 Flash 中。
图标描述符使用主题前缀区分，并由 `e_badge_icons_day` / `e_badge_icons_night` 两张索引表引用，
通过 `enum e_badge_icon_id` 选择图标，以支持设置页即时切换。正常编译不需要这些电脑端渲染库。

在仓库根目录重新生成：

```bash
/usr/bin/python3 examples/L-BT05M2A0-N-BADGE/demo/e_badge/assets/icons/generate_icons.py
# 同时导出 PNG，便于检查原图渲染；输出留在 gccout 下
/usr/bin/python3 examples/L-BT05M2A0-N-BADGE/demo/e_badge/assets/icons/generate_icons.py \
  --preview-dir gccout/e_badge/asset_preview
```
