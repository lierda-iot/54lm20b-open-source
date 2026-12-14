# e_badge 电子吧唧菜单

独立例程：`examples/L-BT05M2A0-N-BADGE/demo/e_badge`，适配 GC9B72 360×360 圆屏和 BL6178 触摸。
采用用户提供的 v3 图标，默认使用白天配色。设置页提供主题选择和字号占位选项；
其余 7 个功能进入只有返回按钮的占位页，返回后保留原选中项。
本阶段不接入录音、音乐播放、定位、相册等业务，也不访问外部 Flash。

## 界面与交互

菜单顺序：**相册 → 录音 → G-sensor → GNSS → 设置 → AI Robot → 探索更多 → 音乐**。

- 中部使用 144×144 图标及名称；底部显示 8 个分页指示点，顶部留空。
- 左滑下一项，右滑上一项，首尾循环；左右箭头也支持点击切换。
- 点击当前图标或名称进入对应页面；左上角返回按钮的触摸范围为 48×48。
- 识别为横向拖动后，图标和文字跟随手指移动；松手超过 60 像素翻页，否则回弹。
- 横向拖动识别门槛为 24 像素，点击允许最多 10 像素移动；竖向移动不会进入功能。
- 切页动画约 200 ms，其间的按压不触发功能进入；滑动松手不会被当作点击。
- 若 BL6178 在按下与松开之间报告输入故障，该次操作取消，避免强制松手引发误点击。

页面只创建一次，3 个轮播面板复用图片和文字，翻页不重复创建整套页面。
菜单和设置页均在 LVGL 主线程处理，不创建业务后台线程。触摸保留 50 ms 补充轮询并关闭周期日志。

## 设置

在主菜单选择“设置”，列表包含：

- **主题设置**：显示当前“白天”或“黑夜”，点击后进入选择页。点击任一选项立即切换全界面的
  背景、文字、菜单图标和返回按钮，选中项显示粉色描边与圆点。返回先回到设置列表，再回到主菜单。
- **字号设置**：仅显示“待开放”占位项，点击不跳转，也不改变字号。

主题在本次开机期间保存在 RAM 中，离开设置页后继续生效；重启恢复编译配置的默认主题，
当前默认白天。此阶段没有将偏好写入 Flash。

## 编译与下载

在工程根目录执行：

```bash
./examples/L-BT05M2A0-N-BADGE/demo/e_badge/build.sh
./examples/L-BT05M2A0-N-BADGE/demo/e_badge/download.sh --dry-run
# 确认连接的是目标板后烧录：
./examples/L-BT05M2A0-N-BADGE/demo/e_badge/download.sh
```

默认 NCS v3.4.0，目标板 `nrf54lm20dk/nrf54lm20b/cpuapp`。
复用 `tools/build/environment.sh`，可通过 `VENV_DIR`、`NCS_BASE`、`TOOLCHAIN_BASE`、`BUILD_DIR`、`BOARD`
覆盖本地环境。默认镜像：`gccout/e_badge/v3.4.0/build/zephyr/zephyr.hex`。
板级显示与 BUCK2 供电复用 `../lcd`，CPU RAM 保留最后 16 KiB 给 FLPR sQSPI 程序。
日志通过 CON1 原生 USB CDC（DTR=1）和 RTT 输出；未启用 Codec、SPI NOR 或 libmad。

`CONFIG_E_BADGE_NIGHT_THEME` 仅决定开机默认主题；两套资源始终一起编入，运行时可在设置中切换。
如需开机默认黑夜，可使用单独的构建目录：

```bash
BUILD_DIR="$PWD/gccout/e_badge/v3.4.0/night" \
  ./examples/L-BT05M2A0-N-BADGE/demo/e_badge/build.sh -- -DCONFIG_E_BADGE_NIGHT_THEME=y
BUILD_DIR="$PWD/gccout/e_badge/v3.4.0/night" \
  ./examples/L-BT05M2A0-N-BADGE/demo/e_badge/download.sh --dry-run
```

确认目标板后，将上述夜间下载命令的 `--dry-run` 去掉即可。默认 `build` 目录仍以白天为开机主题。

## 素材和字体

素材原始位置为 `E:\20B_Badge\菜单\v3`，对应 WSL `/mnt/e/20B_Badge/菜单/v3`。
白天、夜间各 8 个菜单 SVG 及左右箭头已复制到 `assets/icons/svg/`，正常编译不依赖外部磁盘路径。
SVG 在电脑端离线转换为带透明度的 RGB565+A8 图片，原始描边、投影和透明边缘保留。
两套资源以不同符号和图标索引表同时链接，切换时更新 LVGL 图片引用；无需在设备上加载或解析 SVG。
来源和再生成方法见 [图标说明](assets/icons/SOURCE.md)。

菜单文字使用 24 像素 Noto Sans CJK SC Bold 子集；来源、字体许可及再生成方法见
[字体说明](assets/fonts/SOURCE.md)。固件编译直接使用生成的 C 文件，不需要安装图片或字体工具。

## 验证

已通过 NCS v3.4.0 白天/夜间目标编译和下载 `--dry-run`。
菜单 UI 实现阶段曾使用真实 LVGL 控件与模拟指针输入验证两种开机主题下的左右滑动、箭头点击、首尾循环、8 个入口、
返回后保留选择、短拖动回弹、竖向移动取消、触摸故障取消及动画期间点击抑制。
当时的交互验证还覆盖设置列表、白天/黑夜即时切换、重复切换、所有菜单图标更新、字号占位项、
主题页返回设置列表及设置页返回菜单，主题操作同样保留触摸故障取消机制。
已检查主机渲染的菜单、占位页和两套主题的设置/主题选择页；实际面板显示与触摸手感仍需上板确认。
本次开发未烧录设备。

## 代码位置

| 文件 | 用途 |
| --- | --- |
| [e_badge.c](src/e_badge.c) | 显示、触摸初始化和 LVGL 主循环 |
| [e_badge_ui.c](src/e_badge_ui.c) | 8 项轮播、手势与点击处理、设置列表、主题切换和页面返回 |
| [e_badge_display.c](src/lvgl_port/e_badge_display.c) | LVGL RGB565 显示适配 |
| [板级 overlay](boards/nrf54lm20dk_nrf54lm20b_cpuapp.overlay) | BADGE 接线引用和 RAM 保留区 |
| [assets/icons](assets/icons/SOURCE.md) | 用户 v3 SVG、转换脚本和两套固件资源 |
| [assets/fonts](assets/fonts/SOURCE.md) | 文字子集、字体来源和生成脚本 |
