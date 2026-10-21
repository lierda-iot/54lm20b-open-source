# dzbj 手表与图片菜单例程

更新日期：2026-10-21。工程位于 `examples/nrf54LM20B/demo/dzbj/`，目标为 `nrf54lm20dk/nrf54lm20b/cpuapp`，使用 NCS 3.4.0、Zephyr 和外置 LVGL 8.3.10。

本例程演示 GC9B72 显示、开机图片、菜单推入动画，以及手动日期时间、触摸诊断和背光设置。**当前默认运行自动图片轮播，跳过触摸初始化**，用于触摸硬件修复期间验证显示效果。

问题现象、解决方式和待办见 [问题与解决记录](project_memory.md)；SDK 整体设计见 [OpenSDK 框架](../../../../../docs/OPENSDK_FRAMEWORK.md)。

## 1. 编译和烧录

在例程目录执行：

```bash
./build.sh                     # 增量编译
./build.sh -p always           # 需要时执行干净编译
./download.sh --dry-run        # 预览镜像和烧录命令
./download.sh                  # 烧录已编译固件，不重新编译
```

也可以在 OpenSDK 根目录运行 `make build` 或 `make app`。

| 项目 | 默认位置或配置 |
| --- | --- |
| NCS | `/home/rogen/ncs/v3.4.0` |
| 工具链 | `/home/rogen/ncs/toolchains/fbf7391cab` |
| Python 环境 | `/home/rogen/zephyrproject/.venv` |
| 固件 | `gccout/demo_dzbj/v3.4.0/build/zephyr/zephyr.hex`，相对仓库根 |
| 完整编译日志 | `gccout/demo_dzbj/v3.4.0/build.log` |
| 串口 | 230400，8N1 |
| 烧录工具 | 默认 `nrfutil`，可通过 `RUNNER` 修改 |

脚本支持 `NCS_BASE`、`TOOLCHAIN_BASE`、`VENV_DIR`、`BUILD_DIR`、`BOARD` 等环境覆盖。默认复用已有构建；更换应用源目录后，旧 CMake 缓存不能直接复用，需要选择新输出目录或执行一次 `-p always`。

指定设备：

```bash
./download.sh -- --dev-id <设备序列号>
```

## 2. 默认自动轮播

启动流程：

```text
LVGL 初始化 → LCD 初始化 → 显示开机图
→ 等待开机图最短显示时间 → 自动循环五张菜单图
```

默认不初始化 BL6178、不注册触摸输入，也不显示菜单操作按钮，因此不会输出触摸 DOWN/MOVE/UP 日志。

| 顺序 | 菜单图片 | 当前用途 |
| --- | --- | --- |
| 1 | 电子吧唧 | 图片显示 |
| 2 | 姿态检测 | 图片显示 |
| 3 | 工资计算器 | 图片显示 |
| 4 | 定位应用 | 图片显示 |
| 5 | MP3 播放器 | 图片显示 |

切换时，新图从右侧进入，旧图同步向左移出屏幕，使用缓入缓出曲线。两个图片控件循环复用，图片数据保存在 Flash；没有为动画新增两张全屏像素缓冲。

深色十字图 `_attitudefun_360x360` 属于体态检测执行界面，**不参与菜单轮播**，资源和旧页面代码保留。

当前只接通图片显示与导航；相册同步、姿态传感、工资计算、定位和音乐播放业务尚未移植。

## 3. 配置参数

应用配置在 `prj.conf`，选项说明在 `Kconfig`。修改后需要重新编译和烧录。

| 配置 | 当前值 | 作用 |
| --- | --- | --- |
| `CONFIG_APP_LVGL_TRIAL` | `y` | 使用维护中的手表与菜单界面 |
| `CONFIG_APP_IMAGE_MENU_AUTOPLAY` | `y` | 开机直接自动轮播，跳过触摸初始化 |
| `CONFIG_APP_IMAGE_MENU_INTERVAL_MS` | `3000` | 两次切换启动之间的间隔；包含动画时间 |
| `CONFIG_APP_IMAGE_MENU_TRANSITION_MS` | `500` | 一次推入动画持续时间 |
| `CONFIG_APP_BOOT_SPLASH_MS` | `2000` | 开机图最短显示时间，0 表示跳过 |
| `CONFIG_APP_LCD_COLOR_TEST` | `n` | 打开后，在开机图前依次显示红、绿、蓝，各一秒 |
| `CONFIG_APP_TOUCH_POLL_TEST` | `n` | 开启触摸后的轮询诊断；自动播放模式跳过触摸，不执行该诊断 |
| `CONFIG_OPENSDK_LCD_FREQ_HZ` | 默认 `32000000` | LCD sQSPI 频率，由组件 Kconfig 默认值提供 |

轮播配置示例：

```ini
CONFIG_APP_LVGL_TRIAL=y
CONFIG_APP_IMAGE_MENU_AUTOPLAY=y
CONFIG_APP_IMAGE_MENU_INTERVAL_MS=3000
CONFIG_APP_IMAGE_MENU_TRANSITION_MS=500
```

LCD 公共接口当前接受 8/16/32/64MHz。8MHz、32MHz 曾由用户实机确认可用；64MHz 已补齐软件适配，仍需在目标接线上验证波形和稳定性。本例程保持 32MHz 基线。

## 4. 手表与手动操作

将下列配置改为 `n` 并重编译，恢复触摸初始化和开机进入手表主页：

```ini
CONFIG_APP_IMAGE_MENU_AUTOPLAY=n
```

| 页面/入口 | 行为 |
| --- | --- |
| 手表主页 | 显示时分、秒、年月日和星期 |
| Set time | 选择年/月/日/时/分；Apply 校验并保存，Cancel 取消 |
| Menu | 打开五页图片菜单；Prev/Next 或左右滑动切换，Home 返回 |
| Touch | 显示按压状态、坐标、按下/松手计数、触点和按钮点击次数 |
| Light | 10%～100%亮度滑块及快捷按钮，失败时恢复最近成功值 |

软件时钟由 `component/kernel/lierda_api/liot_time/watch_clock.c/.h` 提供，基于系统单调时钟推进；未设置时显示占位符。支持日期校验、闰年和跨日，**没有掉电保持、时区转换或联网校时，重启后需重新设置**。

触摸目前仍有待修复问题，关闭自动播放不代表触摸已恢复。`CONFIG_APP_LVGL_TRIAL=n` 选择的是历史 GUI Guider 入口，其中仍有彩条占位实现，不作为正常菜单运行入口。

## 5. 目录及调用链

```text
dzbj/
├── CMakeLists.txt、Kconfig、prj.conf
├── build.sh、download.sh
├── src/
│   ├── user_main.c/.h          # 启动与 LVGL 主循环
│   ├── lcd_board.c/.h          # 本应用选择屏幕和初始化参数
│   ├── lvgl_port/              # LVGL 显示/触摸适配和 lv_conf.h
│   └── ui/                     # 当前页面、图片菜单及旧 GUI
├── assets/                     # 图片、字体、生成器资源
├── boards/                     # DK 设备树 overlay
└── docs/
    ├── demo_dzbj.md            # 本文
    └── project_memory.md       # 问题、解决方式和待验证项
```

头文件与对应源码同目录。`assets` 中的图片 `.c` 主要保存像素数组和 LVGL 图片描述符，属于资源；业务及交互代码放在 `src/ui`。

当前菜单优先使用已有索引色资源，音乐图仍使用现有真彩色资源；不要把 `images` 和 `images_opt` 中的同名图片同时加入构建。

```text
应用创建/更新 LVGL 对象
→ LVGL 生成待刷新区域的 RGB565 像素
→ src/lvgl_port/sdk_lvgl_display.c
→ liot_lcd.c 公共接口
→ liot_lcdDev_GC9B72.c 器件协议
→ liot_lcd_port.c 的 Zephyr MSPI/QSPI 传输
→ 屏幕；完成后调用 lv_disp_flush_ready()
```

`src/lcd_board.c` 通过 `LIOT_ADD_DISPLAY(liot_gc9b72_dev)` 和 `cfg.lcdDev` 选择屏幕，设置频率、95% 初始背光和复位延时。新增屏幕的方法见 [LCD 公共接口](../../../../../docs/LCD_DEVICE_API.md)。

## 6. 当前 DK 接线

下面是现有 20Pin 模组与 DK 的连接，不是 LSD_SIP BADGE 原理图接线。实际配置以本例程 `boards/` 的 overlay 为准；参考图见 [图一](../../lcd/doc/GC9B72屏幕原理图.png)、[图二](../../lcd/doc/GC9B72转接板引脚图.png)。

| FPC 引脚 | 信号 | 当前连接 |
| --- | --- | --- |
| 1 | VCC | 模组 3.3V 供电 |
| 2 | VDD_EXT | 3.3V，上拉电阻供电，不能遗漏 |
| 3 / 4 | IIC_SCL / IIC_SDA | P1.15 / P1.14，I2C22，100kHz |
| 5 / 6 | TP_RST / TP_INT | P1.11 低有效复位 / P1.10 下降沿输入 |
| 7 / 12 / 14 / 16 | GND | 与开发板共地 |
| 8 | LCD_RST | P2.7，低有效复位 |
| 9 | LCD_CS1 | P2.5 |
| 10 | LCD_CS2 | 当前未使用，不与 CS1 并接 |
| 11 | LCD_BL_CTL | P3.4，PWM21 通道 0 |
| 13 | LCD_TE | 当前未使用 |
| 15 | LCD_CLK | P2.1 |
| 17 / 18 / 19 / 20 | LCD_D3 / D2 / D1 / D0 | P2.0 / P2.3 / P2.4 / P2.2 |

SDA/SCL 已有各 4.7kΩ 电阻上拉到 VDD_EXT。BL6178 使用 7 位地址 `0x2C`，线上写/读地址字节为 `0x58/0x59`。

## 7. 验证及扩展入口

当前五页自动轮播版本编译通过，Flash 1395380B、RAM 366952B；此前自动/手动 UI 回归通过。根目录 UI 电脑端测试现已删除，不再提供对应命令；最新动画和交互仍需上板确认。

上板先检查开机图和五页循环，再观察推入过程有无纹路、残影及卡顿。默认日志应包含 `Boot image displayed`、`Image menu` 和 `Trial page: menu`，并提示触摸输入已关闭。

独立 LCD 吞吐量/小球测试在同级 [lcd 例程](../../lcd/doc/demo_lcd.md)；底层 sQSPI 事务测试在同级 [sqspi 例程](../../sqspi/doc/demo_sqspi.md)。后者不启动手表或 LVGL，也不执行 LCD 驱动的 64MHz 补偿。
