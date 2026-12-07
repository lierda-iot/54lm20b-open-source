# BADGE 九点触摸测试与时钟例程

路径：`examples/L-BT05M2A0-N-BADGE/demo/lcd/`。

默认启动流程已改为 **九点触摸位置测试 → 全部通过 → 时钟主页**。显示、供电和接线使用 BADGE 板配置；时钟、时间设置、亮度及图片菜单复用 `examples/nrf54LM20B/demo/dzbj` 中现有 LVGL 页面和资源。面板仍暂按 GC9B72、360×360、RGB565 驱动。

本板接线依据 [V01 原理图](../../../board_doc/L-BT05M2A0-N-BADGE-1_V01.pdf)和 [pinout](../../../board_doc/LM20B_PERIPHERAL_PINOUT.md)。

## 编译与烧录

```bash
cd /home/rogen/zephyrproject/open_sdk/examples/L-BT05M2A0-N-BADGE/demo/lcd
./build.sh
./download.sh --dry-run
./download.sh
```

默认镜像：`gccout/demo_badge_lcd/v3.4.0/build/zephyr/zephyr.hex`。

此前的 `./build_touch.sh` / `./download_touch.sh` 入口也可用，输出同一启动流程到独立的 `gccout/demo_badge_lcd/v3.4.0/touch/` 目录。两个入口不再包含旧版仅显示坐标十字的循环。

使用 NCS v3.4.0、`nrf54lm20dk/nrf54lm20b/cpuapp` 构建目标和 BADGE overlay。下载默认 runner 为 nrfutil；也可 `RUNNER=jlink ./download.sh`，多个设备时向 runner 传入 `-- --dev-id <序列号>`。本程序不擦写触摸芯片固件。

J-Link 接 GND、TP7/SWCLK、TP8/SWDIO、1.8V VTref，可另接 TP5/nRESET。目标板使用自身 USB/电池供电。应用关键日志通过板载 CON1 的原生 USB CDC ACM 虚拟串口输出；保留 J-Link RTT 通道 0 查看 Zephyr/printk 的早期启动与故障诊断。

## USB 日志查看

烧录后用数据线将 BADGE 的 **CON1 USB** 接到电脑，打开新枚举的 CDC ACM 串口（Windows 的 COM 口，Linux 的 `/dev/ttyACM*`），使能 **DTR=1**。可选择 115200 波特率；此值是 CDC 线路编码，不改变 USB 实际速率。串口软件不打开 DTR 时不会发送。无需额外接 USB-UART 转换器。

启动时先调用 `liot_log_init()`，再初始化 LVGL、供电、LCD 和触摸。USB 初始化不会等待主机，不接电脑仍按原流程运行；初始化前/未打开串口的日志进入 64 块 × 256 字节的有限队列，队满拒绝新日志。要观察完整测试过程，应在开始触摸前打开串口；长时间未连接不能保证保留全部启动日志。

| 日志标签/内容 | 定位范围 |
| --- | --- |
| `lcd_board`：USB 初始化、分辨率、QSPI 频率、复位时序 | USB 日志入口、显示初始化参数及失败阶段 |
| `board_power`：复位、关闭背光和其他模块、BUCK2 设置/使能/读回 | 供电准备及 PMIC I2C 错误 |
| `lcd_board`：初始黑帧提交、亮度、初始化耗时 | 显示传输与背光设置是否成功返回 |
| `badge_watch`：LVGL、BL6178 初始化、输入注册 | 显示界面与触摸启动流程 |
| `[9PT]` / `[9PT RESULT]` | 目标、误差、抖动、通过结果和进入时钟的时间点 |
| `bl6178` / `sdk_lvgl_display` / `trial_ui` | 现有触摸诊断、首次刷新、刷新失败、页面与设置操作 |
| `demo_lcd` / `[LCD ANIM]` / `[LCD BENCH]` / `[LCD VIDEO]` | LCD-only 模式选择、汇总和异常退出 |

九点测试重试原因明确区分为 `RETRY_SHORT`、`RETRY_UNSTABLE`、`RETRY_INVALID` 和 `RETRY_OFF_TARGET`；正常通过为 INFO，重试/输入故障为 WARNING，初始化或传输失败为 ERROR。

新增关键点使用 `LIOT_LOG_*` / `liot_log_printf()`，经公共 LOG → CDC ACM driver → CDC ACM port 输出；已有 `printk` 和 Zephyr `LOG_*` 通过 deferred backend 同时转到 USB，RTT backend 仍保留。USB 初始化失败会通过 `printk` 报错到 RTT，LCD 继续尝试启动；此时直接通过 LOG API 写入的日志不能保证从 USB 送出。

不新增逐帧刷屏日志；复用已有首次刷新/异常日志、动画及测速汇总。供电“读回”指寄存器设置值，首帧“提交”指驱动成功返回，都需要结合实板电压与画面确认。USB 枚举、DTR、拔插及 PMIC 供电路径仍待实板验证。

## 九点测试操作

屏幕显示 3×3 网格的 9 个圆点，按黄色提示逐个触摸：

```text
1 (90,90)    2 (180,90)    3 (270,90)
4 (90,180)   5 (180,180)   6 (270,180)
7 (90,270)   8 (180,270)   9 (270,270)
```

顺序为从左到右、从上到下；所有目标均位于圆屏可视区域。每点按住片刻再松手；通过后变绿，下一点变黄。

默认验收条件：

- 每次按压至少 60ms，并获得至少 3 个 UI 输入样本。
- 按压期间 X/Y 各自最大值与最小值之差均不超过 20 像素。
- 平均坐标与当前目标的欧氏距离不超过 25 像素。
- 必须松手才判定；持续拖过多个目标只算一次按压。

UI 样本来自 BL6178 驱动最新逻辑状态，重复坐标不代表独立的原始硬件帧。测试使用原始 0..359 坐标，不交换轴、翻转、缩放或写入校准参数。

偏差、抖动、按压过短或无效数据会提示重试当前点，不自动跳过。驱动因坏帧或无法恢复的读取错误合成的松手会取消当前按压，不能用来通过测试。初始化失败时显示错误码，停留在测试页，检查供电/接口并复位重试。

USB 日志每次尝试输出目标、均值、X/Y 偏差、抖动跨度、样本数和持续时间，例如：

```text
[9PT] target 1/9: x=90 y=90; hold then lift
[9PT] 1/9 PASS target=(90,90) mean=(92,89) delta=(2,-1) jitter=(4,3) samples=... hold=... ms
```

九点全通过后显示 `9 / 9 PASS`，保持约 1 秒，确认手指已松开，再自动进入时钟主页。九点结果保留在 RAM，并集中输出 `[9PT RESULT]` 日志；重启重新测试，不写入 MCU Flash。

可调整：

| 配置 | 默认值 | 含义 |
| --- | --- | --- |
| `BADGE_TOUCH_TOLERANCE_PX` | 25 | 平均坐标到目标的最大距离 |
| `BADGE_TOUCH_JITTER_PX` | 20 | 按压期间 X/Y 各自最大跨度 |
| `BADGE_TOUCH_HOLD_MS` | 60 | 单次最小按压时间 |
| `APP_TOUCH_POLL_TEST` | y | IRQ + 50ms 轮询及每 2 秒原始帧诊断 |

默认开启轮询以便排查；测试通过本身不能证明 INT 已正常工作。观察 `Touch diag` 的 `irq` 是否随操作增加。单独验证中断路径：

```bash
./build.sh -- -DCONFIG_APP_TOUCH_POLL_TEST=n
./download.sh
```

恢复完整诊断时显式传 `-DCONFIG_APP_TOUCH_POLL_TEST=y`，或 `./build.sh -p always` 恢复默认配置。

## 触摸位置偏差排查

2026-12-04 用户反馈：右半屏的触摸标记明显偏离实际按压位置，当前触摸芯片仍使用出厂固件，尚未刷入供应商 IO1.8V 版本。

已核对这次日志中的原始帧和解析结果：

| 原始帧 | 解析 X/Y |
| --- | --- |
| `01 01 81 05 00 94 FF FF` | 261 / 148 |
| `01 01 80 D4 00 94 FF FF` | 212 / 148 |
| `01 01 81 2E 00 94 FF FF` | 302 / 148 |
| `01 01 80 FF 00 45 FF FF` | 255 / 69 |
| `01 01 81 25 00 C9 FF FF` | 293 / 201 |

这些值与相邻 MOVE 日志连续，跨过 X=200、255→256 时未见突跳。这段采样的 I2C `errors=0`、`invalid=2` 未增加。它支持“所检查帧的高低字节拼接正常”，不能证明触摸芯片测得的坐标与物理按压位置一致，也不能单凭错误计数判断接口电气裕量。

2026-12-07：按要求移除临时的原始帧/坐标配对打印、独立帧解析文件及配套测试，恢复驱动内联解析。保留正常触摸事件、错误处理、九点验收、LCD 关键日志和原有轮询诊断开关。上述采样结论仍作为排查记录，触摸空间偏差根因尚未确认。

## 时钟和设置

复用原 `trial_ui.c`：

| 入口 | 功能 |
| --- | --- |
| 时钟主页 | 时分、秒、日期、星期；上方标记 `9-POINT PASS` |
| Set time | 滚轮设置年月日时分，Apply 校验保存，Cancel 返回 |
| Touch | 实时坐标、按下/松手计数、触点和按钮点击测试 |
| Light | 亮度滑块和 10% / 50% / 100% 快捷设置 |
| Menu | 五页图片菜单，Prev/Next、左右滑动和 Home |

时钟由 `watch_clock` 软件走时，首次未设置时显示 `--:--` / `TIME NOT SET`。没有自动校时、RTC 掉电保持或日期持久化；重启需要重新设置。初始背光为 30%。

## 引脚与供电

| 信号 | MCU / 供电 | 连接 |
| --- | --- | --- |
| LCD CLK / CS | P2.01 / P2.05 | CON4-3 / 4 |
| LCD D0 / D1 | P2.02 / P2.04 | CON4-5 / 6 |
| LCD D2 / D3 | P2.03 / P2.00 | CON4-7 / 8 |
| LCD RST | P1.01，低有效 | CON4-10 |
| LCD LED | P1.24，PWM21/0 | 背光 Q1 |
| TP SDA / SCL | P1.11 / P1.13，I2C22 100kHz | CON4-15 / 16 |
| TP INT | P1.22，低有效，无内部上拉 | CON4-14 |
| TP RST | P1.31，低有效 | CON4-17 |
| TP VDD / LCD VCC | BUCK2=2.9V | CON4-18 / 19 |
| LCD IOVCC | 1.8V | CON4-20 |
| PMIC SCL / SDA | P0.06 / P0.07，I2C30 | nPM1300，地址 0x6B |

TP 地址为 7 位 0x2C，SDA/SCL 的 R49/R50 上拉到 1.8V。1.8V 指接口电平，TP 主电源仍为 2.9V。旧触摸固件若不能接受 1.8V 接口，需要先解决固件/电平问题，软件位置测试不能改变输入门限。

供电阶段将 P0.04 蜂窝、P1.19 Codec 使能置低，保持 LCD/TP 复位与背光关闭；仅配置 nPM1300 BUCK2=2.9V，等待 20ms，再初始化 LCD 并释放 TP。BUCK1 保持给 MCU 供电。寄存器目标值不等于实测电压，TP10 应测约 2.9V，TP9 应测约 1.8V。

禁用 DK 默认 UART、LED、按键、外接 Flash，避免引脚冲突；禁用 NFC 并将 P1.01 配为 GPIO。MCU 无外部 32.768kHz 晶体，使用内部 RC/GRTC LFLPRC。充电参数、USB 输入限流与 LDO1/LDO2 不由本例程配置。

共享 BL6178 驱动从设备树取 RST/INT，DK 仍保留其 P1.11 RST、P1.10 INT 及内部上拉。

## 原 LCD 动画及测速

LCD 基线已提交为 `9c28318`。仍保留其动画和刷屏测速源文件，可独立构建；LCD 模式不链接 LVGL 堆和时钟界面，触摸保持复位。

```bash
BUILD_DIR=../../../../gccout/demo_badge_lcd/v3.4.0/animation ./build.sh -- \
  -DCONFIG_BADGE_LCD_TOUCH_TEST=n -DCONFIG_BADGE_LCD_STARTUP_COLORS=y
BUILD_DIR=../../../../gccout/demo_badge_lcd/v3.4.0/animation ./download.sh
```

全屏传输测速：

```bash
BUILD_DIR=../../../../gccout/demo_badge_lcd/v3.4.0/tx_benchmark ./build.sh -- \
  -DCONFIG_BADGE_LCD_TOUCH_TEST=n -DCONFIG_LCD_VIDEO_BENCH=y \
  -DCONFIG_LCD_VIDEO_TX_ONLY=y
```

LCD 模式使用原 259200 字节帧缓冲和 4KiB 内核堆；时钟模式使用 40 行 LVGL 绘制缓冲与 280KiB 内核堆，两者不会同时链接。构建目录保留 CMake 配置覆盖，切换时按上面的独立目录操作，或 `-p always` 恢复默认。

## 软件验证

```bash
./tests/run_nine_point.sh
```

电脑端测试覆盖目标距离边界、按压时间/样本不足、抖动、非法坐标、错误取消、九点完成、结果保留、长按和毫秒时钟回绕。编译通过和逻辑测试不替代实板电平、点位精度及交互验证；本次未执行实板烧录。

2026-12-03 验证记录：默认版及 touch 入口均编译通过，Flash 1026972 字节、RAM 369168 字节；LCD 动画回归和 DK dzbj 共享驱动回归均通过。九点状态机测试使用 AddressSanitizer/UndefinedBehaviorSanitizer 检查通过；生成设备树、配置内存分支、脚本语法、文档链接和下载 dry-run 已核对。构建仅保留 SDK 原有的 NRF_PLATFORM_LUMOS 弃用提示。

2026-12-04 USB 日志接入验证：默认九点/时钟配置和 LCD-only 动画配置编译链接通过；默认镜像 Flash 1062480 字节、RAM 402120 字节。九点状态机与 CDC/LOG 主机测试均通过，修改的 C 代码格式及 Git 空白检查通过。新增 USB 节点/别名、DTR 依赖及 BC1.2 禁用已核对生成配置；尚未实板烧录验证。
