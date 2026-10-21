# GC9B72 + BL6178 + LVGL 8.3.9 移植到 Zephyr/nRF54LM20DK 详细方案

> 本文保留早期 Cat.1 到 Zephyr 的移植方案，版本和路径描述可能属于当时状态。当前框架见 [OpenSDK 框架](OPENSDK_FRAMEWORK.md)，例程使用见 [dzbj README](../examples/nrf54LM20B/demo/dzbj/docs/demo_dzbj.md)。

> 2026-10-21 目录更新：dzbj 现为单一手表例程，入口在 `src/`、头文件与对应源码同目录、LVGL 适配在 `src/lvgl_port/`、页面在 `src/ui/`、资源在 `assets/`。sQSPI 已移至同级 `sqspi` 例程；LCD 公共测试位于仓库 `component/driver/lcd/tests/`；根目录 UI 电脑端测试已移除。以下旧目录和模式切换描述属于历史记录，当前用法以 dzbj 的 README.rst 为准。


> 目标：将 L_CT4IT02_1698W 工程中的 GC9B72 显示屏 + BL6178 触摸 + LVGL 8.3.9 移植到 Zephyr RTOS，运行在 nRF54LM20DK (nrf54lm20b/cpuapp) 开发板上。

---

## 1. 硬件与平台概况

### 1.1 源平台（LIOT SDK）

| 项目 | 值 |
|------|------|
| 主控 | Cat.1 SoC (LIOT 平台) |
| 显示 | GC9B72, 360×360, RGB565, QSPI 4线 51MHz |
| 触摸 | BL6178, I2C, 地址 0x2C |
| LVGL | 8.3.9, 双全帧缓冲 (506KB), direct_mode |
| UI | NXP GUI Guider 生成 (generated/ 目录) |

### 1.2 目标平台（Zephyr/NCS v3.4.0）

| 项目 | 值 |
|------|------|
| 主控 | nRF54LM20B (Cortex-M33F, 128MHz) |
| SRAM | 511 KB (其中 16KB 保留给 sQSPI 固件) |
| 内部 Flash | 2036 KB RRAM |
| sQSPI | 通过 FLPR RISC-V 协处理器实现的 SoftPeripheral，最高 64MHz Quad 模式，使用固定引脚 P2.0-P2.5 |
| I2C | i2c20-i2c24, i2c30 (与同编号 SPI/UART 共享硬件块) |
| PWM | pwm20, pwm21, pwm22 (仅能驱动 P1/P3 端口引脚) |

### 1.3 关键约束与决策

| 约束 | 决策 |
|------|------|
| 有 sQSPI 外设 | GC9B72 使用 sQSPI 总线 Quad 模式驱动 |
| 带宽 (204Mbps → 256Mbps) | 64MHz × 4线 = 256Mbps，全屏刷新约 10ms，优于原方案 |
| SRAM 511KB | 单全帧缓冲 253KB + LVGL 内存 ~30KB + 系统 ~100KB，可行 |
| NCS 自带 LVGL 9.5.0 | 外挂 LVGL 8.3.9 源码，不用 Zephyr 内置模块 |
| generated/ UI 代码 | 基于 LVGL 8 API，外挂方式可直接复用 |

---

## 2. 引脚分配方案

### 2.1 已占用引脚（DK 板载）

| 功能 | 引脚 |
|------|------|
| UART20 (Console) | P1.16 TX, P1.17 RX, P1.18 RTS, P1.19 CTS |
| LED0-LED3 | P1.22, P1.25, P1.27, P1.28 |
| Button0-Button3 | P1.26, P1.9, P1.8, P0.5 |
| SPI00 默认 (Flash) | P2.1 SCK, P2.2 MOSI, P2.4 MISO, P2.5 CS (被 sQSPI 替代) |
| SPI22 扩展头 | P3.0 MOSI, P3.1 MISO, P3.2 CS, P3.3 SCK |
| PWM20 (LED1) | P1.25 |
| GRTC | P1.7, P0.4 |

### 2.2 LCD — GC9B72 (sQSPI Quad 模式, 64MHz)

sQSPI 使用 FLPR VPR 协处理器控制 Port 2 的固定引脚，不可更改。CSN 固定为 Pin 5。

| 功能 | 引脚 | 方向 | 说明 |
|------|------|------|------|
| sQSPI SCK | P2.1 | 输出 | FLPR VPR 控制，extra-high drive |
| sQSPI DQ0 (MOSI) | P2.2 | 双向 | FLPR VPR 控制 |
| sQSPI DQ1 (MISO) | P2.4 | 双向 | FLPR VPR 控制，pull-up |
| sQSPI DQ2 | P2.3 | 双向 | FLPR VPR 控制，pull-up |
| sQSPI DQ3 | P2.0 | 双向 | FLPR VPR 控制，pull-up |
| sQSPI CSN | P2.5 | 输出 | 固定 Pin 5，低有效 |
| RST | P2.7 | 输出 | GPIO 复位，低有效 |
| BLK | P3.4 | PWM | PWM21 ch0 背光控制 |
| LDO_EN1 | P1.20 | 输出 | 电源 LDO 使能，高有效 |
| LDO_EN2 | P1.21 | 输出 | 电源 LDO 使能，高有效 |

> 说明：sQSPI Quad 模式下无需 DC (Data/Command) 引脚。GC9B72 QSPI 协议通过指令字节 0x32 区分命令和数据，命令通过单线发送，像素数据通过 4 线发送。初始化寄存器序列使用 sQSPI 单线模式 (1-1-1) 发送命令，像素数据使用 Quad 模式 (1-1-4) 发送。

### 2.3 触摸 — BL6178 (I2C on i2c22)

i2c22 与 spi22/uart22 共享硬件块。spi22 在 DK 上未启用（仅定义了 pinctrl），不冲突。

| 功能 | 引脚 | 方向 | 说明 |
|------|------|------|------|
| SDA | P1.14 | 双向 | i2c22 数据 |
| SCL | P1.15 | 输出 | i2c22 时钟 |
| INT | P1.10 | 输入 | GPIO 中断，下降沿触发，内部上拉 |
| RST | P1.11 | 输出 | 复位，低有效 |

### 2.4 接线总结表

```
nRF54LM20DK                    GC9B72 LCD
─────────────                   ──────────
P2.1  (sQSPI SCK) ────────────── SCK
P2.2  (sQSPI DQ0) ────────────── SDA/DQ0 (数据线0)
P2.4  (sQSPI DQ1) ────────────── DQ1 (数据线1)
P2.3  (sQSPI DQ2) ────────────── DQ2 (数据线2)
P2.0  (sQSPI DQ3) ────────────── DQ3 (数据线3)
P2.5  (sQSPI CSN) ────────────── CS
P2.7  (GPIO)      ────────────── RST
P3.4  (PWM21)     ────────────── BLK (背光)
P1.20 (GPIO)      ────────────── LDO_EN1
P1.21 (GPIO)      ────────────── LDO_EN2

nRF54LM20DK                    BL6178 Touch
─────────────                   ────────────
P1.14 (I2C SDA)  ────────────── SDA
P1.15 (I2C SCL)  ────────────── SCL
P1.10 (GPIO INT) ────────────── INT
P1.11 (GPIO)     ────────────── RST

共用
────
GND              ────────────── GND (LCD + TP)
3.3V             ────────────── VCC (LCD + TP, 通过 LDO)
```

---

## 3. 工程目录结构

```
demo_dzbj/
├── CMakeLists.txt                                    # [修改] 集成 LVGL 8 和驱动
├── prj.conf                                          # [修改] Kconfig 配置
├── boards/
│   ├── nrf54lm20dk_nrf54lm20b_cpuapp.overlay         # [修改] 设备树覆盖
│   └── nrf54lm20dk_nrf54lm20b_cpuapp.conf            # [新增] 板级 Kconfig（可选）
├── src/
│   ├── main.c                                        # [重写] LVGL 主任务
│   ├── display/
│   │   ├── gc9b72.c                                  # [新增] GC9B72 sQSPI 显示驱动
│   │   └── gc9b72.h                                  # [新增]
│   └── touch/
│       ├── bl6178.c                                  # [新增] BL6178 I2C 触摸驱动
│       └── bl6178.h                                  # [新增]
├── lvgl/                                             # [复制] LVGL 8.3.9 源码
├── lv_conf.h                                         # [复制+修改] LVGL 配置
└── generated/                                        # [复制] GUI Guider UI 代码和资源
    ├── gui_guider.c/h
    ├── events_init.c/h
    ├── widgets_init.c/h
    ├── setup_scr_*.c
    ├── images/
    └── guider_fonts/
```

### 3.1 文件来源

| 目标位置 | 来源 | 操作 |
|----------|------|------|
| `lvgl/` | 源项目 `driver/src/lvgl/lvgl/` | 整目录复制 |
| `lv_conf.h` | 源项目 `driver/src/lvgl/lv_conf.h` | 复制后修改 |
| `generated/` | 源项目 `driver/src/lvgl/generated/` | 整目录复制 |
| `src/display/` | 新编写 | 基于移植指南 Step 2 |
| `src/touch/` | 新编写 | 基于移植指南 Step 3 |
| `src/main.c` | 新编写 | 基于移植指南 Step 4 |

---

## 4. 设备树 overlay 详细内容

文件：`boards/nrf54lm20dk_nrf54lm20b_cpuapp.overlay`

需要配置的内容：

### 4.1 sQSPI 配置（FLPR VPR + 固定引脚 P2.0-P2.5）

sQSPI 是运行在 FLPR RISC-V 协处理器上的 SoftPeripheral，需要：
- 16KB 保留内存（存放固件 + 虚拟寄存器接口）
- FLPR VPR 节点配置 pinctrl 和中断
- 禁用原 spi00 上的 mx25r64 flash

参考 NCS 自带的 `nrf54l_sqspi.dtsi` 模板，LCD 适配如下：

```dts
/* 引入 NRF_PSEL 等宏 */
#include <zephyr/dt-bindings/gpio/gpio.h>

/* --- sQSPI pinctrl (Port 2 固定引脚, FLPR VPR 控制) --- */
&pinctrl {
    sqspi_default: sqspi_default {
        group1 {
            psels = <NRF_PSEL(SDP_MSPI_SCK, 2, 1)>,
                    <NRF_PSEL(SDP_MSPI_CS0, 2, 5)>,
                    <NRF_PSEL(SDP_MSPI_DQ0, 2, 2)>;
            nordic,drive-mode = <NRF_DRIVE_E0E1>;
        };
        group2 {
            psels = <NRF_PSEL(SDP_MSPI_DQ1, 2, 4)>,
                    <NRF_PSEL(SDP_MSPI_DQ2, 2, 3)>,
                    <NRF_PSEL(SDP_MSPI_DQ3, 2, 0)>;
            nordic,drive-mode = <NRF_DRIVE_E0E1>;
            bias-pull-up;
        };
    };
    sqspi_sleep: sqspi_sleep {
        group1 {
            low-power-enable;
            psels = <NRF_PSEL(SDP_MSPI_SCK, 2, 1)>,
                    <NRF_PSEL(SDP_MSPI_CS0, 2, 5)>,
                    <NRF_PSEL(SDP_MSPI_DQ0, 2, 2)>,
                    <NRF_PSEL(SDP_MSPI_DQ1, 2, 4)>,
                    <NRF_PSEL(SDP_MSPI_DQ2, 2, 3)>,
                    <NRF_PSEL(SDP_MSPI_DQ3, 2, 0)>;
        };
    };
};

/* --- FLPR VPR 协处理器配置 --- */
&cpuflpr_vpr {
    pinctrl-0 = <&sqspi_default>;
    pinctrl-1 = <&sqspi_sleep>;
    pinctrl-names = "default", "sleep";
    interrupts = <76 NRF_DEFAULT_IRQ_PRIORITY>;
    status = "okay";
};

/* --- sQSPI 节点 (保留内存中) --- */
/ {
    reserved-memory {
        #address-cells = <1>;
        #size-cells = <1>;
        ranges;

        softperipheral_ram: memory@2007c000 {
            reg = <0x2007c000 0x4000>;
            ranges = <0 0x2007c000 0x4000>;
            #address-cells = <1>;
            #size-cells = <1>;

            sqspi: sqspi@3b40 {
                compatible = "nordic,nrf-sqspi";
                #address-cells = <1>;
                #size-cells = <0>;
                reg = <0x3b40 0x200>;
                status = "okay";
                zephyr,pm-device-runtime-auto;
            };
        };
    };
};

/* --- 禁用原 spi00 上的 flash --- */
/delete-node/ &mx25r64;

/* --- 禁用 spi00（已被 sQSPI 的 Port 2 引脚替代） --- */
&spi00 {
    status = "disabled";
};
```

> **重要说明**：
> - sQSPI 固件占用 16KB SRAM (0x2007C000-0x2007FFFF)，实际可用 SRAM 降至约 495KB
> - CSN 固定为 P2.5 (Pin 5)，不可更改
> - 数据缓冲区必须 32 位对齐
> - sQSPI 通过 Zephyr MSPI API 访问，不走 SPI API

### 4.2 I2C22 配置

需要在 overlay 中添加 i2c22 pinctrl 定义并启用。

```dts
&pinctrl {
    i2c22_default: i2c22_default {
        group1 {
            psels = <NRF_PSEL(TWIM_SDA, 1, 14)>,
                    <NRF_PSEL(TWIM_SCL, 1, 15)>;
        };
    };
    i2c22_sleep: i2c22_sleep {
        group1 {
            psels = <NRF_PSEL(TWIM_SDA, 1, 14)>,
                    <NRF_PSEL(TWIM_SCL, 1, 15)>;
            low-power-enable;
        };
    };
};

&i2c22 {
    status = "okay";
    pinctrl-0 = <&i2c22_default>;
    pinctrl-1 = <&i2c22_sleep>;
    pinctrl-names = "default", "sleep";
    clock-frequency = <I2C_BITRATE_FAST>;  /* 400kHz */
};
```

### 4.3 PWM21 背光

DK 板已定义 pwm21 pinctrl (P3.4)，只需启用：

```dts
&pwm21 {
    status = "okay";
    /* pinctrl 已在板级 dtsi 中定义 */
};
```

### 4.4 GPIO 引脚定义

LCD 和触摸的 GPIO 引脚通过设备树节点定义，在 C 代码中通过 `GPIO_DT_SPEC_GET` 获取：

```dts
/ {
    lcd_gpios {
        compatible = "gpio-leds";
        lcd_rst: lcd_rst {
            gpios = <&gpio2 7 GPIO_ACTIVE_LOW>;
            label = "LCD RST";
        };
        lcd_ldo_en1: lcd_ldo_en1 {
            gpios = <&gpio1 20 GPIO_ACTIVE_HIGH>;
            label = "LCD LDO EN1";
        };
        lcd_ldo_en2: lcd_ldo_en2 {
            gpios = <&gpio1 21 GPIO_ACTIVE_HIGH>;
            label = "LCD LDO EN2";
        };
    };

    tp_gpios {
        compatible = "gpio-leds";
        tp_rst: tp_rst {
            gpios = <&gpio1 11 GPIO_ACTIVE_LOW>;
            label = "TP RST";
        };
    };

    aliases {
        lcd-rst = &lcd_rst;
        lcd-ldo-en1 = &lcd_ldo_en1;
        lcd-ldo-en2 = &lcd_ldo_en2;
        tp-rst = &tp_rst;
    };
};
```

触摸中断引脚 (P1.10) 在驱动代码中用 `gpio_pin_configure` + `gpio_pin_interrupt_configure` 配置。

---

## 5. Kconfig 配置 (prj.conf)

```ini
# 基础
CONFIG_STDOUT_CONSOLE=y
CONFIG_LOG=y

# 外设驱动
CONFIG_MSPI=y
CONFIG_MSPI_NRF_SQSPI=y
CONFIG_GPIO=y
CONFIG_I2C=y
CONFIG_PWM=y
CONFIG_PINCTRL=y

# 内存 (511KB - 16KB sQSPI固件 = 495KB 可用)
CONFIG_HEAP_MEM_POOL_SIZE=286720
CONFIG_MAIN_STACK_SIZE=8192
CONFIG_SYSTEM_WORKQUEUE_STACK_SIZE=4096

# 不启用 Zephyr 内置 LVGL/Display 模块
# CONFIG_LVGL is not set
# CONFIG_DISPLAY is not set
```

### 5.1 内存计算

| 用途 | 大小 |
|------|------|
| sQSPI 固件 (保留内存) | 16 KB |
| 单全帧缓冲 (360×360×2) | 259,200 bytes (253 KB) |
| LVGL 内部堆 | ~30 KB |
| 系统栈 + 内核 | ~100 KB |
| 剩余可用 | ~96 KB |
| **总 SRAM** | **511 KB** |

`CONFIG_HEAP_MEM_POOL_SIZE=286720` (280KB) 覆盖帧缓冲 + LVGL 动态分配。

---

## 6. CMakeLists.txt

```cmake
cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(demo_dzbj)

# --- LVGL 8.3.9 (外挂，不用 Zephyr 内置模块) ---
set(LVGL_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lvgl)

# LVGL 核心源码
file(GLOB_RECURSE LVGL_CORE_SRCS
    ${LVGL_DIR}/src/*.c
)
# LVGL examples (可选，生产环境可去掉)
# file(GLOB_RECURSE LVGL_EXAMPLES ${LVGL_DIR}/examples/*.c)

# GUI Guider 生成的 UI 代码
file(GLOB GENERATED_SRCS
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/guider_fonts/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/images/*.c
)

# 应用代码
file(GLOB_RECURSE APP_SRCS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.c
)

target_sources(app PRIVATE
    ${APP_SRCS}
    ${LVGL_CORE_SRCS}
    ${GENERATED_SRCS}
)

# Include 路径
target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}              # lv_conf.h
    ${LVGL_DIR}                              # lvgl.h
    ${CMAKE_CURRENT_SOURCE_DIR}/generated    # gui_guider.h 等
    ${CMAKE_CURRENT_SOURCE_DIR}/src          # 驱动头文件
)

# LVGL 需要 LV_CONF_INCLUDE_SIMPLE 宏来找到 lv_conf.h
target_compile_definitions(app PRIVATE
    LV_CONF_INCLUDE_SIMPLE
)
```

---

## 7. lv_conf.h 修改项

从源项目复制 `lv_conf.h` 后，需修改以下配置：

### 7.1 必须修改

```c
/* sQSPI Quad 模式不需要字节交换（与原 QSPI 方案一致） */
#define LV_COLOR_16_SWAP 0    // 保持原值 0

/* 使用 Zephyr 的 k_uptime_get_32() 作为 tick 源，无需手动 lv_tick_inc() */
#define LV_TICK_CUSTOM 1
#define LV_TICK_CUSTOM_INCLUDE <zephyr/kernel.h>
#define LV_TICK_CUSTOM_SYS_TIME_EXPR (k_uptime_get_32())

/* 关闭 examples 编译 */
#define LV_BUILD_EXAMPLES 0
```

### 7.2 建议修改

```c
/* 启用日志便于调试 */
#define LV_USE_LOG 1
#define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
#define LV_LOG_PRINTF 1
```

### 7.3 保持不变

- `LV_COLOR_DEPTH 16` — RGB565
- `LV_MEM_CUSTOM 1` — 使用系统 malloc/free
- 字体、控件、主题配置全部保持

---

## 8. GC9B72 显示驱动 (gc9b72.c)

### 8.1 架构

```
gc9b72_init()
  ├── 电源上电: LDO_EN1, LDO_EN2 拉高
  ├── 硬件复位: RST 拉低 → 延时 100ms → 拉高 → 延时 120ms
  ├── 获取 sQSPI (MSPI) 设备
  ├── 配置 MSPI 设备参数 (64MHz, SPI Mode 0, Quad)
  ├── 发送初始化寄存器序列 (TODO: 用户提供)
  │   └── 初始化命令使用 1-1-1 模式 (单线)
  ├── 开启背光: PWM 输出
  └── 返回

gc9b72_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p)
  ├── 设置窗口: CASET (0x2A) + RASET (0x2B) [1-1-1 模式]
  ├── 写数据命令: 0x32 指令 + Quad 数据 [1-1-4 模式]
  ├── MSPI 传输像素数据
  └── lv_disp_flush_ready(drv)
```

### 8.2 sQSPI (MSPI API) 通信方式

sQSPI 通过 Zephyr MSPI 子系统 API 访问，不使用传统 SPI API。

**初始化命令 (1-1-1 模式)**：命令、地址、数据都走单线
```c
/* 发送初始化命令 — 单线模式 */
void gc9b72_write_cmd(const struct device *mspi_dev, uint8_t cmd, 
                      uint8_t *data, size_t len) {
    struct mspi_xfer xfer = {
        .async       = false,
        .xfer_mode   = MSPI_PIO,
        .tx_dummy    = 0,
        .cmd_length  = 1,
        .addr_length = 0,
        .hold_ce     = false,
        .priority    = 1,
        .packets     = &(struct mspi_xfer_packet){
            .dir         = MSPI_TX,
            .cmd         = cmd,
            .address     = 0,
            .data_buf    = data,
            .num_bytes   = len,
        },
        .num_packet  = 1,
    };
    mspi_transceive(mspi_dev, NULL, &xfer);
}
```

**像素数据 (1-1-4 Quad 模式)**：命令单线，数据 4 线
```c
/* 发送像素数据 — Quad 写入 */
void gc9b72_write_pixels(const struct device *mspi_dev, 
                         uint8_t *data, size_t len) {
    /* 
     * GC9B72 QSPI 协议:
     * - 指令 0x32: Quad Input (1线命令 + 4线数据)
     * - 24bit 地址 (dummy, 可设为 0x000000)
     * - 随后像素数据通过 DQ0-DQ3 四线并行发送
     */
    struct mspi_xfer xfer = {
        .async       = false,
        .xfer_mode   = MSPI_PIO,
        .tx_dummy    = 0,
        .cmd_length  = 1,
        .addr_length = 3,   /* 24-bit address */
        .hold_ce     = false,
        .priority    = 1,
        .packets     = &(struct mspi_xfer_packet){
            .dir         = MSPI_TX,
            .cmd         = 0x32,
            .address     = 0x002C00,  /* 嵌入 RAMWR 命令 */
            .data_buf    = data,      /* 必须 32 位对齐! */
            .num_bytes   = len,
        },
        .num_packet  = 1,
    };
    mspi_transceive(mspi_dev, NULL, &xfer);
}
```

> **注意**：`data_buf` 必须 32 位对齐（sQSPI 硬件限制）。帧缓冲区分配时需确保对齐。

### 8.3 MSPI 设备配置

```c
/* sQSPI 设备配置 */
struct mspi_dev_cfg gc9b72_mspi_cfg = {
    .freq            = 64000000,                    /* 64 MHz */
    .io_mode         = MSPI_IO_MODE_QUAD_1_1_4,    /* 命令单线, 数据四线 */
    .data_rate       = MSPI_DATA_RATE_SINGLE,       /* SDR */
    .cpp             = MSPI_CPP_MODE_0,             /* CPOL=0, CPHA=0 */
    .endian          = MSPI_BIG_ENDIAN,
    .ce_polarity     = MSPI_CE_ACTIVE_LOW,
    .dqs_support     = false,
    .dqs_enable      = false,
};

/* 数据格式配置 (显示面板用) */
/* sQSPI data_fmt: container=32, padding=16, swap=8 → 适合 RGB565 */
```

### 8.4 LVGL 显示驱动注册

```c
#define DISP_HOR_RES 360
#define DISP_VER_RES 360
#define DISP_BUF_SIZE (DISP_HOR_RES * DISP_VER_RES)

static lv_disp_draw_buf_t draw_buf;
static lv_disp_drv_t disp_drv;
static lv_color_t *buf0;  /* 单全帧, 32 位对齐 */

void gc9b72_lvgl_register(void) {
    /* 帧缓冲必须 32 位对齐 (sQSPI 要求) */
    buf0 = (lv_color_t *)k_aligned_alloc(4, DISP_BUF_SIZE * sizeof(lv_color_t));

    lv_disp_draw_buf_init(&draw_buf, buf0, NULL, DISP_BUF_SIZE);

    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = DISP_HOR_RES;
    disp_drv.ver_res = DISP_VER_RES;
    disp_drv.flush_cb = gc9b72_flush_cb;
    disp_drv.draw_buf = &draw_buf;
    disp_drv.full_refresh = 0;
    disp_drv.direct_mode = 0;   /* 单缓冲不用 direct mode */
    lv_disp_drv_register(&disp_drv);
}
```

### 8.5 初始化序列占位

```c
/* TODO: 需要用户提供 GC9B72 初始化寄存器序列
 *
 * 关键注意事项:
 * 1. GC9B72 保持 QSPI 接口模式（与原工程一致，无需切换）
 * 2. 初始化命令通过 1-1-1 (单线) 模式发送
 * 3. 像素数据通过 0x32 指令以 1-1-4 (Quad) 模式发送
 * 4. 初始化序列格式:
 *
 *    struct gc9b72_cmd {
 *        uint8_t cmd;
 *        uint8_t data_len;
 *        uint8_t data[16];
 *        uint16_t delay_ms;
 *    };
 *
 *    static const struct gc9b72_cmd init_sequence[] = {
 *        {0xFE, 0, {}, 0},          // 进入命令模式
 *        {0xEF, 0, {}, 0},          // 进入命令模式2
 *        // ... 更多寄存器配置 ...
 *        {0x11, 0, {}, 120},        // Sleep Out
 *        {0x29, 0, {}, 20},         // Display On
 *    };
 */
```

### 8.6 sQSPI 传输性能分析

| 参数 | 值 |
|------|------|
| 时钟 | 64 MHz |
| 数据线 | 4 线 (Quad) |
| 带宽 | 64 × 4 = **256 Mbps** |
| 全帧数据量 | 360 × 360 × 2 = 259,200 bytes = 2,073,600 bits |
| 理论全帧时间 | 2,073,600 / 256,000,000 = **8.1 ms** |
| 实际 (含指令/地址开销) | 约 **10-12 ms** |
| 帧率 | 约 **80-100 FPS** (全帧刷新，受 LVGL 刷新周期限制) |

与原工程 QSPI 51MHz (204Mbps) 对比，sQSPI 64MHz Quad (256Mbps) 带宽更高，刷新性能优于原方案。

---

## 9. BL6178 触摸驱动 (bl6178.c)

### 9.1 架构

```
bl6178_init()
  ├── 硬件复位: RST 拉低 → 延时 100ms → 拉高 → 延时 50ms
  ├── I2C 初始化验证 (读取 chip ID)
  ├── 配置中断引脚: P1.10 下降沿触发, 内部上拉
  ├── 注册 GPIO 中断回调
  └── 返回

GPIO 中断回调 (tp_irq_handler)
  ├── I2C 读取触摸数据 (注: 不能在 ISR 中直接 I2C 读取)
  ├── 方案: 通过 k_work 提交到工作队列
  └── 工作队列回调中读取 I2C 数据, 放入 k_msgq

bl6178_read_cb(lv_indev_drv_t *drv, lv_indev_data_t *data)
  ├── 从 k_msgq 获取最新坐标
  ├── 延迟释放逻辑 (移植自源项目 lvgl.c:150-291)
  └── 填写 data->point.x, data->point.y, data->state
```

### 9.2 I2C 通信

```c
#define BL6178_I2C_ADDR  0x2C

/* 读取触摸数据
 * TODO: 需要 BL6178 寄存器定义（从 IC 厂商/SDK 获取）
 * 需要知道:
 *   - 触摸状态寄存器地址
 *   - X 坐标寄存器地址
 *   - Y 坐标寄存器地址
 *   - 触摸点数寄存器地址
 *   - 事件类型 (DOWN/MOVE/UP) 寄存器
 */
```

### 9.3 延迟释放逻辑

从源项目移植的触摸事件处理逻辑，解决 LVGL 滑动时的松手坐标问题：

1. 中断触发 → 工作队列读取 I2C → 坐标放入 k_msgq
2. touch_cnt == 0 时标记 `release_pending`
3. LVGL 读取回调中：
   - 有 release_pending：先上报最后一个有效坐标 (PR)，下一次才上报 REL
   - 正常按下：从 msgq 取最新坐标，清空旧数据避免滑动延迟

### 9.4 LVGL 输入设备注册

```c
static lv_indev_drv_t indev_drv;

void bl6178_lvgl_register(void) {
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = bl6178_read_cb;
    indev_drv.long_press_time = 600;
    indev_drv.gesture_limit = 40;
    indev_drv.gesture_min_velocity = 1;
    lv_indev_drv_register(&indev_drv);
}
```

---

## 10. 主程序 (main.c)

```c
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include "display/gc9b72.h"
#include "touch/bl6178.h"
#include "lvgl.h"
#include "generated/gui_guider.h"

lv_ui guider_ui;

int main(void)
{
    printk("demo_dzbj: starting LVGL...\n");

    /* 1. LVGL 核心初始化 */
    lv_init();

    /* 2. 显示驱动初始化 + LVGL 注册 */
    gc9b72_init();
    gc9b72_lvgl_register();

    /* 3. 触摸驱动初始化 + LVGL 注册 */
    bl6178_init();
    bl6178_lvgl_register();

    /* 4. 加载 GUI Guider 界面 */
    setup_ui(&guider_ui);

    /* 5. 主循环 */
    while (1) {
        lv_task_handler();
        k_msleep(5);  /* 5ms 周期, 可调 */
    }
    return 0;
}
```

> 注意：由于 lv_conf.h 中设置了 `LV_TICK_CUSTOM=1` 使用 `k_uptime_get_32()`，不需要手动调用 `lv_tick_inc()`。

---

## 11. 待用户提供

### 11.1 GC9B72 初始化寄存器序列 [必需]

需要一份完整的 GC9B72 寄存器初始化序列，格式为 {命令, 数据, 延时} 表。特别需要：
- 像素格式设置 (RGB565)
- 显示方向 / 扫描方向
- 分辨率窗口配置
- 接口模式保持 QSPI（与原工程一致，sQSPI 可直接支持）

### 11.2 BL6178 I2C 寄存器定义 [必需]

需要 BL6178 的 I2C 寄存器映射：
- 触摸状态寄存器 (是否有触摸)
- 触摸点数寄存器
- X/Y 坐标寄存器 (高低字节)
- 事件类型寄存器 (DOWN/MOVE/UP)
- Chip ID 寄存器 (用于初始化验证)

---

## 12. 验证步骤

### Phase 1 — 编译通过

```bash
cd ~/zephyrproject/demo_dzbj
west build -b nrf54lm20dk/nrf54lm20b/cpuapp --pristine
```

### Phase 2 — LCD 点亮

1. 确认 sQSPI/MSPI 通信正常 (用逻辑分析仪抓波形，确认 Quad 数据线)
2. 发送初始化序列后屏幕背光亮起
3. 填充纯色验证显示正确 (红/绿/蓝)

### Phase 3 — LVGL 显示

1. 先用一个简单的 lv_label 测试文字显示
2. 确认 RGB 颜色正确 (LV_COLOR_16_SWAP)
3. 加载 GUI Guider 界面验证完整 UI

### Phase 4 — 触摸响应

1. 确认 I2C 能读到 BL6178 chip ID
2. 触摸屏幕能读到坐标数据
3. LVGL 控件能响应触摸事件
4. 滑动手势流畅 (延迟释放逻辑验证)

---

## 13. 后续工作

1. **LVGL 9 迁移文档**: 当前方案稳定后，编写从 LVGL 8.3.9 到 9.5.0 的迁移操作文档
2. **异步传输**: MSPI API 支持异步模式，可在 sQSPI 传输期间让 CPU 做其他工作
3. **部分刷新优化**: 利用 LVGL dirty area 只刷新变化区域
4. **低功耗**: 空闲时可通过 PM 挂起 sQSPI (zephyr,pm-device-runtime-auto 已启用)
5. **Tearing Effect**: 可利用 sQSPI 的 GPIO 同步机制避免撕裂
