# LCD 设备接口与扩展方式

2026-10-20：参考 Cat.1 OpenSDK 的设备操作表和公共 API 分层，实现于当前 nRF54L / Zephyr 工程。接口风格相近，不兼容 Cat.1 预编译库的 ABI，不能直接链接其 `libliot_lcd.a`。

## 目录和职责

```text
component/
├── driver/lcd/
│   ├── CMakeLists.txt
│   ├── Kconfig
│   ├── inc/liot_lcdDev.h                 # 驱动侧传输契约
│   └── src/liot_lcdDev_GC9B72.c          # 屏协议、初始化表、设备对象
└── kernel/
    ├── lierda_api/liot_lcd/
    │   ├── liot_lcd.h                   # 公共 API、配置、设备操作表
    │   ├── liot_lcd.c                   # 句柄、校验、分发、串行调用
    │   └── liot_lcd_internal.h          # 公共层和平台后端内部接口
    └── port/zephyr/liot_lcd_port.c      # MSPI/GPIO/PWM/PM/64MHz

examples/nrf54LM20B/demo/
├── lcd/
│   ├── lcd_board.h                      # LCD 例程画布尺寸和句柄
│   └── lcd_board.c                      # LCD 例程设备选择和初始化配置
└── dzbj/
    ├── inc/lcd_board.h                  # 手表应用画布尺寸和句柄
    └── src/lcd_board.c                  # 手表应用设备选择和初始化配置
```

旧的 `component/driver/lcd/gc9B72/gc9b72.c/.h` 已移除。`liot_gc9b72_dev` 是唯一公开的 GC9B72 设备对象，型号相关函数均为驱动文件内的 `static` 函数。应用和 LVGL 不再直接调用 `gc9b72_*()`。

## 调用方式

包含公共头文件，声明设备对象，将它写入配置。`LIOT_ADD_DISPLAY` 仅展开为 `extern const liot_hal_lcdDev_t` 声明；驱动源码仍需加入 CMake，实际设备选择由 `cfg.lcdDev` 完成。

```c
#include "liot_lcd.h"

LIOT_ADD_DISPLAY(liot_gc9b72_dev);

static liot_lcd_handle_t lcd;

int display_init(void)
{
    const liot_lcd_config_t cfg = {
        .lcdDev = &liot_gc9b72_dev,
        .interface = {
            .type = LIOT_LCD_INTERFACE_QSPI,
            .qspi = {.speed = 64000000, .sync = true},
            .blk = {.type = LIOT_LCD_BACKLIGHT_PWM, .initial_level = 95},
            .rst = {.assert_ms = 100, .release_ms = 120},
        },
    };
    return liot_lcd_init_ex(&cfg, &lcd);
}

int display_image(const uint16_t *pixels)
{
    return liot_lcd_write(lcd, 0, 0, 359, 359, pixels);
}
```

也可使用 `lcd = liot_lcd_init(&cfg)`，失败返回 NULL；`liot_lcd_init_ex()` 返回具体负 errno，成功时写出句柄。配置在初始化时复制，局部配置变量无需长期保留；设备对象须为静态生命周期。

屏幕选择和初始化配置放在各自应用内：手表使用 `demo/dzbj/src/lcd_board.c`，独立 LCD 例程使用 `demo/lcd/lcd_board.c`。两者各自声明 `LIOT_ADD_DISPLAY`、设置 `cfg.lcdDev` 和速率等参数，分别使用本应用的 `board_lcd` 句柄；不再通过 common 目录共享配置。画布固定为当前应用的 360×360；板级初始化检查设备报告尺寸是否匹配。LVGL 从 `liot_lcd_get_info()` 读取显示尺寸。

## 两个方向的调用链

```text
初始化：
board_lcd_init()
  → liot_lcd_init_ex(config, &handle)
    → Zephyr port_open：复位、总线参数、高速配置
    → lcdDev->func.init(handle)：面板初始化命令
    → 设置初始背光

刷图：
liot_lcd_write(handle, 区域, 像素)
  → 公共层检查句柄和区域，持锁并获取运行时 PM 引用
  → lcdDev->func.fill(handle, ...)
    → GC9B72 设置窗口、打包 RGB565、组合命令头
    → liot_hal_lcd_transmit(handle, packet)
      → Zephyr 后端设置单/四线和时钟
      → mspi_transceive()
  → 恢复单线命令模式，释放 PM 引用和锁
```

`liot_lcdDev.h` 面向屏驱动，定义完整传输包及发送/延时接口。包的 instruction、address、头长度和线宽由屏驱动提供，Zephyr 后端不含 GC9B72 的寄存器命令或初始化表。RAMWR 的头和像素仍在同一 CS 事务内发送。

公共 `fill` 回调表示写入像素，`full` 回调表示纯色填充，沿用参考工程命名。`liot_lcd_clear_screen()` 调用 `full`；普通图像调用 `fill`；行跨度或字节交换通过 `write_strided` 扩展操作实现，不要求上层先复制局部矩形。

## 已提供的接口

| 接口 | 用途 |
| --- | --- |
| `liot_lcd_init/init_ex` | 绑定设备与配置，初始化 |
| `liot_lcd_close` | 关闭背光并释放实例；失败时保留可用句柄供重试 |
| `liot_lcd_get_info/get_frequency` | 读取设备信息及请求的总线频率 |
| `liot_lcd_write` | 写入连续 RGB565 区域 |
| `liot_lcd_write_area` | 区域写入，可选纯色和输入字节交换 |
| `liot_lcd_write_area_strided` | 在较大画布中按源行跨度读取区域 |
| `liot_lcd_clear_screen` | 全屏填色 |
| `liot_lcd_set_brightness/get_brightness` | 设置/读取已成功应用的背光等级 |
| `liot_lcd_display_on/off` | 面板显示开关 |
| `liot_lcd_sleep_in/out` | 面板睡眠控制 |
| `liot_lcd_refresh` | 可选延迟提交接口；当前 GC9B72 为同步写入，无此回调，返回 `-ENOTSUP` |

坐标为包含末端点的矩形；像素缓冲由调用者提供并保留至函数返回。RGB565 默认为数值形式，字节交换选项描述输入存储顺序。错误统一使用负 errno，例如无效参数 `-EINVAL`、无效句柄 `-EBADF`、不支持操作 `-ENOTSUP`、实例占用 `-EBUSY`；平台和驱动错误保留原值。

## 当前范围和硬件配置

- 目前实现一个同步 QSPI、RGB565、0° 方向的硬件显示实例；不声明已支持 SPI、I²C、其他色深、旋转或异步 DMA。重复打开返回 `-EBUSY`，关闭后可以重新选择设备。关闭后的句柄不可继续使用，也不可与正在使用它的线程并发关闭。
- 公共调用由 Zephyr mutex 串行化。驱动回调内不能递归调用公共 LCD API，应调用 `liot_lcdDev.h` 的传输接口；公共 API 不可用于 ISR。
- 总线速率明确支持 8/16/32/64MHz；64MHz 需构建时开启 `CONFIG_OPENSDK_LCD_FREQ_HZ=64000000` 才编入 nRF 高速适配。`command_speed=0` 时自动选择像素同频，64MHz 下则使用 8MHz 命令事务。板级例程的请求频率来自该 Kconfig 配置。
- 64MHz 的 BIAS 和采样修正集中在完整的 Zephyr LCD 后端内，由设备初始化开启；同文件保留公开 nrfx API 的链接包装，以防 SDK 每次传输重写采样延迟。运行时恢复后会重新应用 BIAS，没有独立的 64MHz 启动文件，不改安装目录中的 SDK。
- MSPI `sqspi`、复位别名 `lcd-rst` 和背光 `pwm21` 仍从当前 DK 设备树获取。runtime 配置控制频率、复位时长、初始背光；任意总线实例、PWM 通道和引脚切换尚需扩展设备树后端。LSD_SIP 原理图接线未在本次任务中替换。
- GC9B72 保留原初始化序列、40 行暂存区、单线窗口命令、四线像素写入及字节顺序，没有新增全屏缓冲。触摸芯片固件和协议保持不变，仅移除其对旧 GC9B72 头文件的尺寸依赖。

## 增加其他屏幕

1. 在 `component/driver/lcd/src/` 新增器件 `.c`，包含 `liot_lcdDev.h`。
2. 实现 `init`、`fill`、`full` 并提供设备尺寸、接口和色深信息；按能力添加 `addrSet`、行跨度、显示/睡眠等操作。未支持的可选操作置 NULL。
3. 定义 `const liot_hal_lcdDev_t liot_xxx_dev`，把源码加入 LCD CMake。
4. 调用端 `LIOT_ADD_DISPLAY(liot_xxx_dev)`，将 `cfg.lcdDev` 指向它，并检查应用缓冲与设备尺寸匹配。
5. 协议差异留在器件驱动；总线类型或硬件实例差异扩展平台后端。不能仅修改 `info.interface` 就宣称新总线已支持。

## 验证

```bash
python3 component/driver/lcd/tests/run_host_test.py
python3 tests/dzbj/trial_ui/run_host_test.py
./examples/nrf54LM20B/demo/lcd/build.sh
./examples/nrf54LM20B/demo/dzbj/build.sh
```

独立目录中的主机测试覆盖两个不同设备表的选择和分发、配置复制、初始化失败、无效句柄/区域、可选操作、亮度失败、锁与 PM 平衡、32/64MHz 频率选择、RGB565 连续/带行跨度/交换字节及 LVGL UI 回归。独立 LCD 例程的电脑端测试已移除，动画与 FPS 使用开发板例程验证。主机测试和编译不替代实际硬件显示及 64MHz 波形验证。

本次目标构建通过（nRF54LM20B / NCS 3.4.0）：

| 应用 | 配置频率 | Flash | RAM |
| --- | --- | --- | --- |
| 独立 LCD | 64MHz | 70928 字节 | 306824 字节 |
| dzbj 手表 | 32MHz | 757492 字节 | 367144 字节 |

独立 LCD 的 RAM 较重构前增加 48 字节，无新增全屏缓存；GC9B72 初始化序列保持不变。公共头通过 C++17 语法检查，最终 ELF 确认导出只读设备对象及公共 API。未烧录验证。
