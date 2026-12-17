# Lierda SDK for nRF54LM20B 中文说明

**中文 | [SDK 入口](README.md)**

# 1 简介

Lierda SDK（OPENSDK）是 Lierda 面向 Nordic nRF54LM20B 主控开发的软件开发套件。当前工程以 **nRF54LM20B** 为主要适配目标，基于 **nRF Connect SDK（NCS）v3.4.0** 和 **Zephyr RTOS**，通过统一功能接口、器件驱动、平台适配和板级例程，帮助开发者完成外设接入与应用开发。

SDK 提供显示、触摸、USB CDC ACM 收发与日志、音频 Codec、软件时钟及图形/音频第三方组件。本文介绍主控资源、SDK 架构、公共组件及开发环境；具体板卡的外设选型、引脚、供电、运行流程和验证说明由对应例程文档维护。

`precfg`、`ota`、`secboot` 等目录为预留目录，目录存在不代表已实现相关功能。组件可用范围以公共接口、构建配置、组件说明及正式发布功能清单为准。

# 2 OPENSDK 框架

OPENSDK 从开发与使用角度划分为基础平台层、SDK 系统层和用户层。

```text
+---------------------------------------------------------------------+
| 用户层                                                              |
| examples/<硬件>/demo/<例程>/                                         |
| 用户业务、交互界面、例程配置、设备树 overlay                          |
+---------------------------------------------------------------------+
| SDK 系统层                                                          |
|                                                                     |
| 公共功能接口：kernel/lierda_api/                                     |
|   LCD API    Codec API    LOG API    Time API                        |
|                  |                         |                        |
| 器件驱动：driver/                   第三方组件：thirdparty/          |
|   LCD    Touch    Codec    CDC ACM     LVGL    libmad                |
|                  |                                                  |
| 平台适配：kernel/port/zephyr/                                        |
|   总线、GPIO、PWM、电源、同步、线程及平台资源管理                     |
+---------------------------------------------------------------------+
| 基础平台层                                                          |
| nRF Connect SDK / Zephyr RTOS / nrfx / Nordic 工具链                  |
| 调度、内存、系统时钟、中断、原生驱动及协议栈                          |
+---------------------------------------------------------------------+
| 硬件：nRF54LM20B / Lierda 模组 / 产品板                              |
+---------------------------------------------------------------------+
```

## 2.1 基础平台层

基础平台由 NCS、Zephyr 及其依赖提供，负责系统启动、任务调度、内存管理、中断、时钟和原生外设控制。NCS 使用 west 管理多个源码仓库，编译系统采用 CMake、Kconfig 和 Ninja。

当前工程使用外部安装的 NCS 工作区和匹配工具链，安装位置可通过环境变量指定。`component/basePkg/ncs/README.md` 说明安装后的依赖布局，本仓库不包含完整 NCS 源码和工具链。

## 2.2 SDK 系统层

系统层采用模块化设计，主要包括：

| 模块 | 职责 |
| --- | --- |
| `kernel/core` | 共享应用入口，连接 Zephyr 启动与 `user_main()` |
| `kernel/lierda_api` | 公共类型、参数检查、生命周期和功能流程 |
| `driver` | 器件命令、初始化时序、通信协议及器件能力 |
| `kernel/port/zephyr` | 封装 Zephyr 总线、GPIO、PWM、线程和同步操作 |
| `thirdparty` | 按各组件原有许可集成第三方代码 |

例如，显示调用路径为：

```text
用户应用 / LVGL
    -> liot_lcd 公共接口
    -> 所选 LCD 器件驱动
    -> liot_lcd_port 平台适配
    -> Zephyr MSPI / GPIO / PWM
```

日志由 `liot_log` 处理等级和格式，经通用 CDC ACM 驱动及其 Zephyr port 输出；CDC ACM 同时提供通用字节收发能力，不另设 LOG 专用 driver 或 port。上述分层用于说明公共组件的职责，现有 BL6178 驱动仍直接使用 Zephyr I2C/GPIO 接口，并未单独拆出触摸平台层。

## 2.3 用户层

用户代码按硬件和例程放在 `examples/` 中。使用共享入口的应用采用以下启动路径：

```text
Zephyr 启动
    -> component/kernel/core/main.c: main()
    -> 所选例程的 int user_main(void)
```

`user_main()` 在 Zephyr 主线程中执行，主线程栈大小由 `CONFIG_MAIN_STACK_SIZE` 配置。各例程只提供一个应用入口；已有独立 `main()` 的应用应按自身构建方式接入。

引脚及硬件连接使用设备树和 pinctrl 配置，功能选项使用 Kconfig，源码选择使用 CMake。用户应通过公共头文件调用功能，通过板级配置选择器件和资源。

# 3 目录结构

以下列出公共组件及 SDK 支持目录；`<board>`、`<example>` 表示板卡与例程的目录组织约定，具体内容见 [examples/](examples/)。空目录仅表示预留，`gccout/` 和本机缓存不作为源码发布内容。

```text
open_sdk/
├── component/
│   ├── CMakeLists.txt
│   ├── Kconfig
│   ├── basePkg/
│   │   └── ncs/
│   │       └── README.md              # NCS 依赖与安装目录说明
│   ├── driver/
│   │   ├── CMakeLists.txt
│   │   ├── cdc_acm/                   # USB CDC ACM 收发及队列
│   │   ├── codec/                     # ES8311、ES8374 驱动
│   │   ├── lcd/                       # GC9B72 显示驱动
│   │   ├── pmic/                      # nPM1300 侧键事件与 Ship 模式
│   │   └── tp/
│   │       └── bl6178/                # BL6178 触摸驱动
│   ├── kernel/
│   │   ├── CMakeLists.txt
│   │   ├── core/                      # 共享启动入口
│   │   ├── include/                   # 内部头文件预留
│   │   ├── lierda_api/
│   │   │   ├── liot_codec/            # 音频接口
│   │   │   ├── liot_lcd/              # 显示接口
│   │   │   ├── liot_log/              # 日志接口
│   │   │   ├── liot_pmic/             # 电源管理接口
│   │   │   └── liot_time/             # 软件时钟
│   │   └── port/
│   │       └── zephyr/                # CDC ACM、Codec、LCD、PMIC 平台适配
│   ├── thirdparty/
│   │   ├── lvgl/                      # 图形库
│   │   └── mp3/
│   │       └── libmad-0.15.1b/         # MP3 解码库
│   ├── precfg/                        # 配置组件预留，含 inc/、src/
│   ├── ota/                           # OTA 预留
│   └── secboot/                       # 安全启动组件预留
├── examples/
│   └── <board>/
│       ├── board_doc/                 # 对应板卡的硬件资料
│       └── demo/
│           └── <example>/             # 应用、配置及例程说明
├── config/                            # SDK 公共配置预留
├── docs/
│   ├── COMMIT_CONVENTION.md           # 提交信息规范
│   ├── CHANGELOG.md                   # SDK 版本变更记录
│   └── commit_history.txt             # 导出的提交历史
├── rules/
│   ├── PROJECT_GUIDE.md               # 工程规范，部分历史内容待同步
│   ├── GIT_COMMIT_RULES.md             # 现有 Git 提交规范
│   ├── BUILD_ENVIRONMENT.md            # 环境安装说明，部分历史内容待同步
│   └── ncs_kconfig_cache.cmake         # 公共 CMake 缓存兼容处理
├── tools/
│   ├── build/
│   │   └── environment.sh             # 环境选择、检查及加载
│   ├── precfg/                        # 生成工具预留，当前为空
│   └── toolchain/                     # 本地工具链安装预留
├── gccout/                            # 本机构建产物
├── .gitignore
├── Makefile                           # 历史快捷入口，待同步整理
├── README.md                          # SDK 入口，部分历史内容待同步
└── README_ZH.md                       # 本中文说明
```

# 4 支持的型号

当前主要适配主控为 **nRF54LM20B**。

| 主控 | CPU | 最高主频 | 片上 Flash / NVM | 片上 RAM |
| --- | --- | --- | --- | --- |
| nRF54LM20B | Arm Cortex-M33，支持 FPU、DSP、TrustZone | 128 MHz | 2036 KB RRAM（2 MB 档位） | 512 KB |

nRF54LM20B 的片上非易失程序存储器采用 **RRAM**，并非传统 Flash；NCS 将其接入 flash API 和存储分区机制。容量以官方规格的 **2036 KB NVM、512 KB RAM** 为准，参见 [Nordic 存储与封装规格](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/overview.html-features_and_peripherals)。上表仅统计片上资源，容量单位 KB 按 1024 字节计算，不包含外接存储器。

上述容量是芯片总资源，不是应用可独占空间。引导程序、存储分区、协议栈、线程栈、堆、显示缓冲和协处理器预留都会影响可用容量。当前 NCS 安全地址映射下的初始应用 SRAM 节点为 511 KB，最终分配应以生成的 `zephyr.dts`、分区配置及链接结果为准。

存储布局由 SoC 定义、分区和应用配置共同决定；板级设备树只描述对应硬件连接，不能改变芯片物理容量。其他主控型号需要单独适配和验证。

# 5 外设资源

以下列出 **nRF54LM20B 芯片级资源**，包括通信、音频、模拟、计时、无线和加速单元。实例数结合 [官方外设实例表](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/chapters/memory.html-topic)及当前 NCS 的器件定义核对；芯片能力不代表本 SDK 已为每项外设提供公共 API 或完成实板验证。

表中的速率分别指总线时钟、物理层比特率或采样率；定时器列出计时时钟/分辨率，模拟及加速单元不具有统一的通信速率。实际速率还受引脚、驱动强度、负载、电气时序、外接器件及软件配置限制。

## 5.1 GPIO 与串行通信

| 外设 | 数量 | 实例 / 通道 | 速率及能力 |
| --- | --- | --- | --- |
| GPIO | 4 个端口，最多 66 个引脚 | P0 / P1 / P2 / P3；封装决定引出数量 | P2 为最高 64 MHz I/O 端口，P0/P1/P3 最高 8 MHz；不是 CPU 软件翻转频率保证 |
| GPIO 任务/事件 GPIOTE | 2 组，共 12 个专用通道 | GPIOTE20：8 通道，连接 P1/P3；GPIOTE30：4 通道，连接 P0 | 按输入事件或硬件任务触发；P2 无 GPIOTE 与 SENSE 唤醒功能 |
| UART / UARTE | 7 路 | UARTE00、20、21、22、23、24、30 | UARTE00 最高 **4 Mbps**，其余 6 路最高 **1 Mbps**；支持全双工和 EasyDMA |
| SPI 主机 / SPIM | 7 路 | SPIM00、20、21、22、23、24、30 | SPIM00 时钟最高 **32 MHz**，其余 6 路最高 **8 MHz** |
| SPI 从机 / SPIS | 7 路配置选择 | SPIS00、20、21、22、23、24、30，与对应串行实例复用 | 按当前 [SPIS 电气规格](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/elspec.html-unique_1767930305)，比特率最高 **8 Mbps**；还需满足主机时序 |
| I2C 主机 / TWIM | 6 路 | TWIM20、21、22、23、24、30 | **100 / 400 kHz**；[TWIM 章节](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/twim.html)另列 **1 MHz** 支持，需满足上拉电阻与总线电容条件，并核对当前驱动支持 |
| I2C 从机 / TWIS | 6 路配置选择 | TWIS20、21、22、23、24、30，与对应串行实例复用 | [TWIS](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/twis.html)支持 **100 / 400 kHz** |
| USB 2.0 Device / USBHS | 1 路 | 原生 USB 设备控制器 | [USBHS](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/usbhs.html)支持 **480 Mbps HS / 12 Mbps FS / 1.5 Mbps LS**；无 USB Host / OTG 功能 |
| sQSPI / MSPI 软件外设 | 由 1 个 VPR00 协处理器承载 | FLPR / VPR SoftPeripheral，非独立硬件 QSPI 控制器 | 由 VPR 固件、时钟和 I/O 时序共同决定，具体可用频率由所用 SoftPeripheral 实现及板级配置给出 |

UART/SPI 的数量与最高速率见 [官方功能概览](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/keyfeatures_html5.html)，GPIO 端口限制见 [Nordic GPIO 端口说明](https://academy.nordicsemi.com/courses/nrf54l-series-express-course/lessons/lesson-2-power-domains-event-system-and-gpio/topic/gpio-ports-and-pin-planning/)。GPIO 引出数为 QFN52：32、CSP61：40、CSP98：66；模组及产品板的可用引脚还会受到内部接线和占用情况限制。

**串行实例互斥：**编号相同的 UARTE、SPIM、SPIS、TWIM、TWIS 共用寄存器及硬件资源，每组同一时间只能选择一种模式。因此不是 7 路 UART、7 路 SPI 主机、7 路 SPI 从机和 6 路 I2C 可以全部同时工作；00 组支持 UART/SPI，20、21、22、23、24、30 六组支持 UART/SPI/I2C。[共享资源说明](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/twim.html-concept_efd_mxp_xr)

sQSPI 不计入上述 7 组串行实例，但其引脚及协处理器资源仍需单独分配。SPI 单线时钟、sQSPI 四线数据传输和显示帧率是不同指标，不能直接等同。

## 5.2 音频、模拟与计时资源

| 外设 | 数量 | 实例 / 通道 | 速率、时钟或分辨率 |
| --- | --- | --- | --- |
| PDM 数字麦克风接口 | 2 组，每组最多 2 声道 | PDM20 / PDM21；每组共用时钟和数据输入，支持左右声道麦克风 | [PDM](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/pdm.html)输出 **8 / 16 / 32 / 48 kHz、16-bit PCM**；支持 768 kHz、800 kHz、1.024 / 1.28 / 1.536 / 2.048 / 2.56 / 3.072 MHz 麦克风时钟，按时钟与抽取比组合选择 |
| TDM / I2S 音频接口 | 1 组，全双工 | TDM；每帧最多 8 个输入/输出时隙，I2S 可选单声道或立体声 | [TDM](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/tdm.html)支持 **8 / 16 / 24 / 32-bit** 样本；PCLK 为 32 MHz、ACLK 为 24 MHz，分频后生成串行时钟；采样率由时隙数和槽宽共同决定 |
| PWM | 3 组，每组 4 通道，共 12 通道 | PWM20 / PWM21 / PWM22 | 计数时钟 **125 kHz～16 MHz**；输出频率由分频、COUNTERTOP 和计数模式决定，同组 4 通道共用周期、占空比独立 |
| SAADC | 1 组，8 个可编程通道 / 外部模拟输入 | AIN0～AIN7，转换器由各通道共享 | **10-bit 最高 2 MS/s**；过采样模式下 **12-bit 125 kS/s、14-bit 62.5 kS/s**；不是每个通道都能独占 2 MS/s |
| 比较器 COMP / LPCOMP | 1 组共享资源，二选一 | 高速比较器或低功耗比较器模式 | 电压阈值比较，不适用总线比特率；响应时间取决于模式和功耗配置，LPCOMP 支持低功耗唤醒 |
| 正交解码器 QDEC | 2 组 | QDEC20 / QDEC21，每组 A/B 相输入及可选 LED 输出 | [采样周期](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/qdec.html-register.sampleper?contentId=05SEcVN3~plqtagwMqZeNg)可选 **128 µs～131072 µs**；这是采样周期，非保证可解码的编码器最高转速 |
| 通用定时器 TIMER | 7 组，最高 32-bit | TIMER00、10、20、21、22、23、24 | 输入时钟：00 组最高 **128 MHz**，10 组 **32 MHz**，20～24 组 **16 MHz**；计时时钟再按 `2^PRESCALER` 分频 |
| 全局实时时基 GRTC | 1 组，12 个捕获/比较通道 | GRTC，SYSCOUNTER 为 52-bit | [GRTC](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/grtc.html)分辨率 **1 µs**；含可在 System OFF 使用的时基，计时精度取决于时钟源 |
| 看门狗 WDT | 2 组 | WDT30 / WDT31 | [WDT](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/wdt.html?contentId=DG7rvY9OV1uL_lvC730~_g)使用 **32.768 kHz** 低频时钟，超时由重载值配置 |
| 片上温度传感器 TEMP | 1 组 | TEMP | 任务触发测温，不适用总线速率；测量周期由应用配置 |

音频时钟需区分 **采样率 Fs** 与 **串行位时钟 BCLK**：`BCLK = Fs × 每帧时隙数 × 每槽位宽`。例如 48 kHz、双声道、16-bit 槽宽需要 1.536 MHz BCLK。当前 Codec 平台实现限制为 16-bit、双时隙、采样率不超过 48 kHz，不能将芯片 TDM 的全部能力视为公共 Codec API 已支持。[TDM 时钟配置](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/tdm.html-topic)

PWM 单向计数时，`f_out = 16 MHz / (2^PRESCALER × COUNTERTOP)`；双向计数再除以 2。COUNTERTOP 范围为 3～32767，按寄存器参数推算，单向计数的最高输出频率约 5.33 MHz，此时占空比分辨率很低；**16 MHz 是计数时钟，不是 PWM 输出频率**。[PWM 计数机制](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/pwm.html-concept_l3d_smw_nr?contentId=KDXXSBthqIDawSIiz9yuUg)、[COUNTERTOP 规格](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/pwm.html-register.countertop?contentId=WB9XzHphvzm9Aj07tUNZnA)

ADC 速率与分辨率以 [官方功能概览](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/keyfeatures_html5.html)为依据；多通道扫描、过采样、输入源阻抗和采集时间会影响实际采样吞吐。TIMER、GRTC 及 DMA 等资源还可能被内核、无线协议栈或驱动占用，应用应按最终配置分配，不能按总数量直接视为空闲数量。

## 5.3 无线、NFC 与片上加速

| 资源 | 数量 | 速率或能力 |
| --- | --- | --- |
| 2.4 GHz 多协议无线电 RADIO | 1 套，共享无线硬件 | Bluetooth LE：**1 / 2 Mbps、LE Coded 125 / 500 kbps**；IEEE 802.15.4：**250 kbps**；私有 GFSK：**1 / 2 / 4 Mbps**。协议共存需要调度，不是多套独立无线电 |
| NFC-A 标签接口 NFCT | 1 路 | **13.56 MHz** 载波、**106 kbps**；为 NFC-A 监听/标签功能，不是 NFC 读卡器 |
| CRACEN / KMU | 各 1 组 | 加密加速、随机数与密钥管理；吞吐取决于算法、数据长度及驱动，无统一串口式速率 |
| Axon NPU | 1 组，nRF54LM20B 特有 | 神经网络推理加速；性能由模型和软件栈决定，当前 SDK 未接入独立演示 |
| RISC-V 协处理器 VPR | 1 个 | 最高 **128 MHz**，可承载 sQSPI 等 SoftPeripheral |

无线速率见 [RADIO 规格](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/radio.html)，协处理器与 NPU 能力见 [官方功能概览](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/keyfeatures_html5.html)，NFC 参数见 [NFCT 规格](https://docs.nordicsemi.com/r/bundle/ps_nrf54lm20a/page/nfct.html?contentId=iXd6MHh0eHVQabPZ3L19Xw)。这些均为芯片能力，实际可用协议和功能取决于 NCS 软件栈、板级射频设计和应用配置。

各板卡实际启用的外设、速率、供电及引脚连接由 [examples/](examples/) 下对应的例程文档维护。

# 6 开发环境与例程入口

## 6.1 环境与依赖

当前环境脚本面向 **Linux x86_64 / Windows WSL2 + Ubuntu**。Windows 用户在 WSL 的 Bash 环境中使用工程脚本。

| 依赖 | 当前基线或用途 |
| --- | --- |
| nRF Connect SDK | 工程版本标识为 `v3.4.0`；需要完整 west 工作区 |
| Nordic 工具链 | 环境脚本默认 bundle ID 为 `fbf7391cab` |
| Python 环境 | 匹配工具链的 Python 3.12 虚拟环境及 NCS 所需依赖 |
| west、CMake、Ninja | 工作区管理、配置、编译及烧录入口 |
| Git、Bash、GNU Make | 源码管理、脚本和快捷命令 |
| nRF Util / J-Link | 按所选 runner 准备烧录与调试工具 |

安装后的目录应类似：

```text
~/ncs/
├── v3.4.0/
│   ├── .west/
│   ├── nrf/
│   ├── zephyr/
│   ├── nrfxlib/
│   ├── modules/
│   └── bootloader/
└── toolchains/fbf7391cab/

~/zephyrproject/
├── .venv/
└── open_sdk/
```

完整布局及路径含义见 [NCS 依赖说明](component/basePkg/ncs/README.md)，环境准备见 [编译环境与依赖安装](rules/BUILD_ENVIRONMENT.md)。后者包含历史例程信息，当前保留范围以本 README 和实际目录为准。

环境文档记录的 nrf 基线为 `99553055607b2e9885fbc80ccd11fa9da81c2df0`，Zephyr 基线为 `bf801e4e3d19e1ffa76164346480cb7734dd2800`。复现时需核对真实提交，不能仅依据安装目录名判断依赖一致。

在已安装匹配依赖的前提下，于 SDK 根目录执行：

```bash
export OPENSDK_ROOT="$PWD"
export NCS_VERSION="v3.4.0"
export NCS_BASE="$HOME/ncs/v3.4.0"
export TOOLCHAIN_BASE="$HOME/ncs/toolchains/fbf7391cab"
export VENV_DIR="$OPENSDK_ROOT/../.venv"

# 加载并检查环境；不会安装或升级依赖
source "$OPENSDK_ROOT/tools/build/environment.sh"
"$VENV_DIR/bin/python" -m west --version
```

`NCS_BASE` 指向完整 NCS 工作区根目录，`TOOLCHAIN_BASE` 指向整个工具链包，`VENV_DIR` 指向 Python 虚拟环境。

## 6.2 应用配置

nRF54LM20B 应用使用 NCS/Zephyr 的 CMake、Kconfig 和设备树机制。公共组件由应用显式接入，SDK 不统一指定所有应用的引脚、外接器件、供电方式或日志输出端口。

| 文件 / 目录 | 职责 |
| --- | --- |
| `CMakeLists.txt` | 选择源码、头文件路径和所需公共组件 |
| `Kconfig` | 定义可配置功能、参数范围和默认值 |
| `prj.conf` | 选择应用启用的功能及参数 |
| `boards/` | 描述目标板卡的引脚、总线和器件连接 |
| `src/` | 实现应用入口、业务逻辑及必要的板级组装 |
| `doc/` 或例程 README | 记录该应用的依赖、编译方式、接线和验证方法 |

使用共享启动入口时，应用提供 `int user_main(void)`。若应用自行提供 `main()`，应避免重复链接 `component/kernel/core/main.c`。

## 6.3 编译与烧录

在 [examples/](examples/) 中选择对应硬件的例程，按例程说明确认目标板、所需源码与资源、配置文件及脚本依赖完整后，再执行该例程的编译和烧录入口。

`build.sh`、`download.sh` 和根目录 Makefile 是构建封装，实际编译仍由 NCS/Zephyr 完成。脚本参数、默认构建目录、探针选择及功能覆盖以例程自身文档为准；尚在整理或仅预留的工程不视为可直接运行的例程。

CMake 命令行覆盖的 `CONFIG_...` 可能保留在构建缓存中。切换配置、主控或工具链后，应按构建工具要求重新配置或执行干净构建。旧构建缓存和历史镜像不能证明当前源码可以重新构建。

## 6.4 构建输出

本机构建输出统一放在 `gccout/` 下，具体子目录由应用或脚本指定。普通单镜像 Zephyr 工程通常包含：

```text
gccout/<example>/<ncs-version>/<build-directory>/
├── CMakeCache.txt
└── zephyr/
    ├── zephyr.hex                 # 烧录镜像
    ├── zephyr.elf                 # 调试及链接分析
    ├── .config                    # 最终 Kconfig 配置
    └── zephyr.dts                 # 最终设备树
```

其他输出由构建配置决定。源码、构建缓存与发布镜像分别管理，`gccout/` 不纳入源码版本控制。多镜像或启用升级功能的应用应按其构建方案选择完整镜像，不能将普通应用镜像直接当作 OTA 包。

## 6.5 调试与日志

调试接口、目标供电、接口电平及探针连线由实际硬件决定，操作说明放在对应例程中。烧录前确认目标型号、板级配置及镜像来源一致。

公共日志接口由 `liot_log` 提供，CDC ACM 收发由 `liot_cdc_acm` 及其 Zephyr 平台层提供。API、队列、连接和 DTR 行为见 [CDC ACM 接入说明](component/driver/cdc_acm/README.md)。日志端口、等级及 RTT/UART 等后端由应用配置选择。

WSL 内访问 USB 探针需要配置 USB 透传和相应权限，操作见 [Microsoft WSL USB 指南](https://learn.microsoft.com/en-us/windows/wsl/connect-usb)。具体环境准备见现有环境文档。

# 7 工程规范与文档

## 7.1 开发约定

公共代码放在 `component/`，板级供电策略、页面、图片资源和应用流程放在例程目录。新增器件按实际职责接入功能接口、器件驱动和平台适配，纯软件服务无需额外创建硬件层。

- 引脚、总线实例、器件地址及电源连接放在设备树 overlay。
- 功能选项与参数范围放在 Kconfig，例程启用项放在 `prj.conf`，源码选择放在 CMake。
- 自有 C 代码采用一致命名，模块前缀与所属文件对应，控制语句的大括号另起一行。
- 公共头文件采用 Doxygen 注释，说明参数方向、单位、返回值、线程限制和缓冲区所有权等接口契约。
- 文件移动同步更新构建、脚本和文档引用；提交前按实际改动进行检查，不把旧构建结果当作当前验证结果。

详细规则见下表。

## 7.2 现有说明

| 文档 | 内容与当前状态 |
| --- | --- |
| [NCS 依赖说明](component/basePkg/ncs/README.md) | 安装布局、工具链、虚拟环境和路径变量 |
| [工程介绍与目录规范](rules/PROJECT_GUIDE.md) | 分层、组件职责和配置约定；涉及已删除例程的条目待同步 |
| [Git 提交规范](rules/GIT_COMMIT_RULES.md) | 提交粒度、信息格式和审查要求 |
| [编译环境与依赖安装](rules/BUILD_ENVIRONMENT.md) | 环境准备及固定依赖基线；涉及历史工程的命令待同步 |
| [CDC ACM 接入说明](component/driver/cdc_acm/README.md) | 通用收发、日志分层、队列和连接行为 |
| [BADGE 录音机](examples/L-BT05M2A0-N-BADGE/demo/audio_recorder/README.md) | 15 秒 RAM 录音、Flash 历史、播放与删除 |
| [Codec 组件说明](component/driver/codec/README.md) | 音频接口、平台限制、来源及历史验证环境 |

## 7.3 提交与发布记录

`docs/` 中以下文件分别维护提交约定、用户关心的 SDK 版本变化和导出的 Git 历史。CHANGELOG 中的未发布变更不代表已经正式发布：

| 文件 | 内容 |
| --- | --- |
| [COMMIT_CONVENTION.md](docs/COMMIT_CONVENTION.md) | 提交信息格式、变更类型及示例 |
| [CHANGELOG.md](docs/CHANGELOG.md) | 各发布版本的功能、修复及兼容性变化 |
| [commit_history.txt](docs/commit_history.txt) | 按发布需要导出的提交历史 |

# 8 例程组织与验证

板级应用统一放在 [examples/](examples/) 下，按 `examples/<board>/demo/<example>/` 组织。对应目录维护硬件型号、外接器件、引脚和供电、操作流程、配置参数、编译/烧录命令及测试点。

SDK 主文档中的片上资源表用于说明 nRF54LM20B 的能力；某项功能的应用支持范围，以组件接口和例程说明为准。新增或移植应用时，应同时检查源码依赖、CMake、Kconfig、设备树、资源文件及平台接口。

验证记录应注明源码版本、NCS/工具链、构建配置及实际执行结果，区分编译检查、软件逻辑验证和实板验证。历史结果不自动覆盖后续目录整理或代码变更。

# 9 工具

当前仓库中的工具与规则如下：

| 路径 | 当前用途 |
| --- | --- |
| `tools/build/environment.sh` | 选择并检查 NCS、工具链和虚拟环境，设置构建所需环境变量 |
| `tools/precfg/` | 空目录预留，尚无配置生成器；当前配置由设备树和 Kconfig 管理 |
| `tools/toolchain/` | 本地安装预留；采用外部安装时无需复制工具链到此处 |
| `rules/ncs_kconfig_cache.cmake` | 清理特定 NCS 派生配置的错误缓存项 |
| 例程 `build.sh` / `download.sh` | 构建与烧录入口，当前公共依赖待迁移 |

公共构建、公共烧录及固件发布归档工具尚未迁入 `tools/`。后续发布归档应包含实际镜像、板型、版本、源码提交、依赖基线及校验值，目前没有实现这些功能的自动打包脚本。

west、CMake、Ninja、nRF Util、J-Link 和串口终端按开发环境要求外部安装。NCS、工具链与 Python 虚拟环境不重复纳入本 SDK 源码仓库。

# 10 许可协议

本 SDK 包含 Lierda 自研代码、Nordic/NCS 组件和第三方代码，授权条件以各文件版权头、组件许可证及正式交付协议为准。本 README 不为整个源码包统一授予新的许可，也不替代随组件提供的授权文件。

| 内容 | 许可依据 |
| --- | --- |
| Lierda 自研组件 | 按其源码版权头及 Lierda 正式发布授权说明执行 |
| NCS、Zephyr 及 Nordic 组件 | 按其各自许可证和适用条件执行 |
| LVGL | [MIT 许可证](component/thirdparty/lvgl/LICENCE.txt) |
| libmad | 源文件声明 GPL v2 或后续版本，见 [许可文本](component/thirdparty/mp3/libmad-0.15.1b/COPYING)及组件源码版权头 |
| 其他移植或第三方代码 | 保留原有版权、许可与来源说明 |

分发启用 libmad 的组合固件前，应确认适用授权及源码提供义务；将其编成静态库不会自动改变原许可证。涉及自研组件预编译交付时，应同时提供公共头文件、版本与 ABI/工具链要求、许可说明及必要的第三方声明。
