# BADGE LCD 驱动例程

本例程位于 `examples/L-BT05M2A0-N-BADGE/demo/lcd/`，参考
`examples/nrf54LM20B/demo/lcd/` 移植，复用公共 LCD API、GC9B72 面板驱动及
Zephyr sQSPI 后端。引脚和供电依据
[本板 V01 原理图](../../../board_doc/L-BT05M2A0-N-BADGE-1_V01.pdf)及
[pinout](../../../board_doc/LM20B_PERIPHERAL_PINOUT.md)。

实际屏幕控制器暂未确认，按用户要求先沿用 GC9B72、360×360、RGB565 初始化。
分辨率检查使用驱动描述信息，不代表已读出面板硬件 ID。若实际型号不同，需要替换
`src/lcd_board.c` 中选择的面板器件及相应驱动实现。

## 默认行为

1. 将蜂窝电源 P0.04、Codec 电源 P1.19 置低，触摸复位 P1.31 保持低。
2. 保持 LCD 复位有效、背光关闭。通过 nPM1300 原生 regulator 驱动把 BUCK2
   设为 2.9V 并使能，等待 20ms。BUCK1 继续按硬件配置提供 MCU 的 1.8V。
3. LCD 复位：有效 100ms，释放后等待 120ms，再执行 GC9B72 初始化。
4. 清屏后开启 30% 背光，依次显示红、绿、蓝、白、黑，每色 250ms。
5. 播放小球动画，目标 60 次区域更新/秒，屏幕和 RTT 日志显示实际 FPS。

没有启用 LVGL 或触摸采样。充电器、电池参数、USB 输入限流与 LDO1/LDO2 不由本例程配置。
PMIC 驱动按设备树保留 96ms Ship 唤醒时间和单键长按复位配置。

## 本板接线

| 信号 | MCU 引脚 | 外部连接 |
| --- | --- | --- |
| LCD_CLK | P2.01 | CON4-3 |
| LCD_CS | P2.05 | CON4-4 |
| LCD_D0 | P2.02 | CON4-5 |
| LCD_D1 | P2.04 | CON4-6 |
| LCD_D2 | P2.03 | CON4-7 |
| LCD_D3 | P2.00 | CON4-8 |
| LCD_RST | P1.01，低有效 | CON4-10 |
| LCD_LED | P1.24，PWM21 通道 0 | Q1 栅极，1kHz、高有效 |
| PMIC_SCL | P0.06，I2C30 | nPM1300 E3 |
| PMIC_SDA | P0.07，I2C30 | nPM1300 E5，地址 0x6B |

CON4-20 接 1.8V，CON4-18/19/23 接屏幕 2.9V 电源。原理图 R40=150kΩ
使 BUCK2 冷启动默认输出 3.0V，例程将其切换为软件控制的 2.9V。
日志中的 BUCK2 电压是寄存器目标值；实际电压请测 TP10，MCU 电源请测 TP9。

设备树独立描述本板连线，不包含 DK 应用的 overlay。关闭 DK 默认 UART、LED、按键、
SPI Flash 等节点，避免占用本板蜂窝、Codec 和触摸引脚。MCU 未接 32.768kHz 晶振，
因此禁用 LFXO，系统低频时钟/GRTC 使用内部 RC；原理图 X1 属于 GNSS。

## 编译与烧录

默认沿用本仓库的 NCS v3.4.0、`nrf54lm20dk/nrf54lm20b/cpuapp` SoC/内存配置，
在本例程目录运行：

```bash
cd /home/rogen/zephyrproject/open_sdk/examples/L-BT05M2A0-N-BADGE/demo/lcd
./build.sh
./download.sh --dry-run
./download.sh
```

默认产物：`gccout/demo_badge_lcd/v3.4.0/build/zephyr/zephyr.hex`。
构建日志：`gccout/demo_badge_lcd/v3.4.0/build.log`，均相对于 OpenSDK 根目录。
烧录脚本只烧录已有产物，默认 runner 为 nrfutil；也可使用
`RUNNER=jlink ./download.sh`。多个设备时可向默认 runner 传递
`./download.sh -- --dev-id <序列号>`。

J-Link 接线：GND、TP7/SWCLK、TP8/SWDIO、VTref/MCU 1.8V；可另接 TP5/nRESET。
目标板由电池或 USB 供电，确认 MCU 1.8V 电源已建立。日志使用 RTT 通道 0，
通过 J-Link RTT Viewer 等工具读取，不使用 DK UART 或 USB CDC 串口。

## 运行配置

| 配置 | 默认值 | 用途 |
| --- | --- | --- |
| `CONFIG_BADGE_LCD_BRIGHTNESS` | 30 | 背光占空比，0～100 |
| `CONFIG_BADGE_LCD_STARTUP_COLORS` | y | 启动颜色检查 |
| `CONFIG_OPENSDK_LCD_FREQ_HZ` | 32000000 | 像素事务频率；寄存器事务固定 8MHz |
| `CONFIG_LCD_VIDEO_BENCH` | n | 连续全屏图像测速，优先于小球动画 |
| `CONFIG_LCD_VIDEO_TX_ONLY` | n | 全屏测速时仅重复传输预生成图像 |
| `CONFIG_LCD_DEMO_ANIMATION` | y | 小球动画；关闭则运行基础刷屏测速 |
| `CONFIG_LCD_ANIMATION_FPS` | 60 | 动画目标更新频率，1～120 |
| `CONFIG_LCD_ANIMATION_PARTIAL` | y | 只刷新小球旧/新位置及变化的 FPS 区域 |
| `CONFIG_LCD_BENCH_FRAMES` | 120 | 测速帧数 |
| `CONFIG_LCD_BENCH_REPEAT` | y | 循环测速 |

例如降低像素频率到 8MHz：

```bash
./build.sh -- -DCONFIG_OPENSDK_LCD_FREQ_HZ=8000000
```

运行基础红绿蓝填充、全屏像素及局部区域测速：

```bash
./build.sh -- -DCONFIG_LCD_VIDEO_BENCH=n -DCONFIG_LCD_DEMO_ANIMATION=n
```

全屏纯传输测速使用单独输出目录，保留默认动画镜像：

```bash
BUILD_DIR=../../../../gccout/demo_badge_lcd/v3.4.0/tx_benchmark ./build.sh -- \
  -DCONFIG_LCD_VIDEO_BENCH=y -DCONFIG_LCD_VIDEO_TX_ONLY=y \
  -DCONFIG_BADGE_LCD_STARTUP_COLORS=n
BUILD_DIR=../../../../gccout/demo_badge_lcd/v3.4.0/tx_benchmark ./download.sh
```

CMake 命令行覆盖会保留在对应构建目录；`./build.sh -p always` 恢复 `prj.conf`。
动画与测速复用一个 259200 字节的完整 RGB565 缓冲，驱动另有 40 行暂存区。
报告的 FPS 是实际写屏速率，不是面板扫描频率；CON4-2 的 TE 未连接。

## 验证与定位

2026-12-02：NCS v3.4.0 默认动画版本及独立全屏纯传输测速版本均编译通过；完成生成设备树与配置核对、烧录脚本 dry-run。默认动画固件 Flash 80240 字节、RAM 308416 字节，测速固件 Flash 79920 字节、RAM 308416 字节。构建存在 SDK 自带的 NRF_PLATFORM_LUMOS 弃用提示。
尚未烧录实板，面板型号、颜色、背光亮度和实际 FPS 需要上板确认。

- 无日志：检查 J-Link VTref、RTT 通道和 MCU 电源；日志不在 UART 上。
- `nPM1300 BUCK2 unavailable`：检查 PMIC SDA/SCL、上拉电源及 I2C30 接线。
- 有日志但屏幕不亮：先测 TP9/TP10，再检查 CON4、复位及背光 Q1/R53。
- 背光亮但无图：确认实际面板控制器，检查六根 sQSPI 信号，可降至 8MHz 再定位。
- USB 供电时复位：检查输入能力及系统负载；例程保留 PMIC 默认输入限流，未自动提高。
