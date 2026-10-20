# nRF54L / Zephyr OpenSDK目录与分层方案

> 2026-10-20 目录更新：dzbj 现为单一手表例程，入口在 `src/`、头文件在 `inc/`、LVGL 适配在 `src/lvgl_port/`、页面在 `src/ui/`、资源在 `assets/`。sQSPI 已移至同级 `sqspi` 例程；LCD 公共测试位于仓库 `component/driver/lcd/tests/`，UI 测试位于 `tests/dzbj/trial_ui/`。以下旧目录和模式切换描述属于历史记录，当前用法以 dzbj 的 README.rst 为准。


日期：2026-10-15。

目标平台：nRF54LM20B + nRF Connect SDK（NCS）/ Zephyr。
参考工程：`D:\WorkSpace\Lierda\SVN\branch\nRF54L\LM20B\doc\cat.1_prj\cat1.bis_opencpu_internal`。
新工作区：`/home/rogen/zephyrproject/open_sdk`。
当前项目：`/home/rogen/zephyrproject/open_sdk/examples/nrf54LM20B/demo/dzbj`（已从原`demo_dzbj`目录迁入）。

本文以新工作区已经建立的目录为准，替代此前以`demo_dzbj/sdk/`、`application/`为核心的方案。参考工程使用`components/`，本工程按约定使用单数`component/`。

**当前进度：工程已迁入统一仓库，并完成首轮组件归位、唯一入口拆分和LVGL适配分离；CMake/Kconfig已接入组件，两种构建模式均验证通过。第2节是目标骨架，当前实施边界及文件位置以第11节和根目录组件迁移记录为准。NCS及工具链仍使用外部安装。**

## 当前 dzbj 目录（2026-10-20）

```text
examples/nrf54LM20B/demo/
├── dzbj/
│   ├── CMakeLists.txt、Kconfig、prj.conf
│   ├── build.sh、download.sh
│   ├── src/
│   │   ├── user_main.c、lcd_board.c
│   │   ├── lvgl_port/       # 显示/输入回调和 lv_conf.h
│   │   └── ui/              # 当前页面及保留的旧 GUI
│   ├── inc/                 # 应用声明
│   ├── assets/              # 图片和字体
│   ├── boards/              # DK 设备树
│   ├── docs/                # 调试文档和历史资料
│   └── project_memory.md
└── sqspi/                   # 独立底层硬件测试
    ├── CMakeLists.txt、Kconfig、prj.conf
    ├── build.sh、download.sh
    ├── src/、inc/、boards/
    └── README.md

component/driver/lcd/tests/  # LCD 公共接口/传输验证
tests/dzbj/trial_ui/         # UI 电脑端验证
```

以下保留此前的整体框架规划和迁移历史，涉及 dzbj 的旧 app/driver/demo/tests 布局时，以上当前目录及 README.rst 为准。

## 1. 第一阶段范围

包含SDK初始化及能力状态、日志、必要的OS适配、显示、触摸、手动日期时间、LVGL适配及原有应用。

沿用参考工程的底层组件、公共API、项目应用与示例分层。Zephyr负责芯片启动、内存初始化、调度器和设备树；Cat.1的底包二进制、应用镜像入口、链接脚本及FreeRTOS实现不直接移植。首版只实现Zephyr后端。

NCS源码和工具链采用独立版本管理，为后续SDK升级留出空间。OTA、安全启动、预置文件、TTS等目录只预留，不在首版引入功能；触摸固件自动升级也不纳入首版。

## 2. 已建立的目标目录骨架

以下树列出已建立的目标目录骨架。迁入后项目中还保留`src/`、`lvgl/`、`generated/`、`watch_earth_2015/`及原有构建/配置文件；待分层拆分完成再移入各目标位置。

```text
open_sdk/
├── component/
│   ├── basePkg/
│   │   └── ncs/
│   │       └── v3.4.0/
│   ├── driver/
│   │   ├── lcd/
│   │   │   ├── inc/liot_lcdDev.h
│   │   │   └── src/liot_lcdDev_GC9B72.c
│   │   └── tp/
│   │       └── bl6178/
│   ├── kernel/
│   │   ├── core/
│   │   ├── include/
│   │   ├── lierda_api/liot_lcd/  # 已实现公共 LCD API
│   │   ├── opensdk_api/
│   │   │   ├── inc/
│   │   │   │   └── opensdk/
│   │   │   └── src/
│   │   └── port/
│   │       └── zephyr/
│   ├── ota/
│   ├── precfg/
│   │   ├── inc/
│   │   └── src/
│   ├── presetfile/
│   ├── secboot/
│   ├── thirdparty/
│   │   └── lvgl/
│   └── tts/
├── config/
├── docs/
├── examples/
│   └── nrf54LM20B/
│       └── demo/
│           └── demo_dzbj/
│               ├── app/
│               │   ├── inc/
│               │   └── src/
│               │       └── ui/
│               ├── boards/
│               ├── demo/
│               │   ├── inc/
│               │   └── src/
│               │       └── sqspi_test/
│               ├── docs/
│               ├── driver/
│               │   ├── inc/
│               │   └── src/
│               │       └── lvgl/
│               │           ├── generated/
│               │           └── watch_earth_2015/
│               └── tests/
│                   ├── display/
│                   ├── sdk/
│                   └── trial_ui/
├── gccout/
├── rules/
└── tools/
    ├── precfg/
    └── toolchain/
```

## 3. 目录职责与计划文件

以下文件名是最终实现约定；原工程已有文件随项目迁入，组件层新增文件尚未创建。

| 位置 | 职责与计划文件 |
| --- | --- |
| 工作区根目录 | 后续建立统一构建入口，选择项目、应用模式、NCS及工具链；具体文件在实施时创建 |
| `component/basePkg/ncs/v3.4.0/` | 独立NCS west工作区，容纳`nrf/`、`zephyr/`、`modules/`、`nrfxlib/`、`bootloader/`等manifest管理的源码；当前为空 |
| `component/kernel/core/` | `sdk.c`管理初始化顺序、错误汇总及组件能力；`main.c`作为唯一Zephyr入口，初始化SDK并调用选中的用户入口 |
| `component/kernel/include/` | SDK内部公共声明，例如内部组件状态；不作为应用公开API目录 |
| `component/kernel/opensdk_api/inc/opensdk/` | `sdk.h`、`sdk_types.h`、`sdk_error.h`、`sdk_log.h`、`sdk_os.h`、`sdk_touch.h`、`sdk_time.h`，定义面向应用的公共契约 |
| `component/kernel/opensdk_api/src/` | `sdk_touch.c`、`sdk_time.c`（规划，LCD 已单独采用 liot_lcd API），实现参数检查、设备状态、事件访问及软件日历；硬件协议交给器件驱动 |
| `component/kernel/port/zephyr/` | `sdk_os.c`、`sdk_log.c`，将SDK所需的延时、单调时钟、同步及日志映射到Zephyr |
| `component/driver/lcd/inc/`、`src/` | 公共驱动传输头 `liot_lcdDev.h` 与各屏源文件；GC9B72 通过设备操作表导出，见 [LCD 接口](../../../../../docs/LCD_DEVICE_API.md) |
| `component/kernel/lierda_api/liot_lcd/` | 已实现 `liot_lcd.h/.c` 公共契约和分发；替代早期规划中的 sdk_display 接口 |
| `component/kernel/port/zephyr/liot_lcd_port.c` | 已实现 LCD 的 MSPI、GPIO、PWM、PM 和 64MHz 后端 |
| `component/driver/tp/bl6178/` | `bl6178.c/.h`，实现复位、I²C、INT、采样、原始帧解析及错误处理；不注册LVGL，不自动升级器件固件 |
| `component/thirdparty/lvgl/` | LVGL第三方源码位置；需与NCS自带LVGL二选一参与链接，版本及配置随迁移确认 |
| `component/precfg/inc/`、`src/` | 预留公共配置解析/适配组件；引脚和设备实例仍以Zephyr设备树为准，暂不复制Cat.1的INI生成逻辑 |
| `component/ota/`、`secboot/` | 预留OTA和安全启动组件，后续按需求与NCS能力集成，不重复放置上游bootloader源码 |
| `component/presetfile/`、`tts/` | 预留预置文件及语音组件，首版不实现 |
| `config/` | SDK级公共配置和版本选择约定；产品特有配置放在对应项目中 |
| `rules/` | 后续放共享CMake/Kconfig构建规则；参考Cat.1构建分层，不直接复用其Makefile规则和链接参数 |
| `tools/toolchain/` | 预留独立工具链版本目录；SDK版本与对应工具链关系显式记录，不依赖全局PATH碰巧匹配 |
| `tools/precfg/` | 预留配置生成工具；有明确生成需求后再实现 |
| `docs/` | SDK级架构、API、NCS升级和移植说明；后续可建立`OPENSDK_FRAMEWORK.md`、`OPENSDK_API.md`、`OPENSDK_PORTING.md` |
| `gccout/` | 构建产物根目录，按项目、NCS版本和构建模式隔离；不作为源码目录 |
| `examples/nrf54LM20B/demo/dzbj/` | 当前产品工程所在位置；后续建立项目`CMakeLists.txt`、`Kconfig`、`prj.conf`和构建入口 |
| `examples/nrf54LM20B/demo/dzbj/inc/`、`src/` | `user_main.h/.c`负责产品启动、开机图片及页面生命周期；`src/ui/`放`trial_ui.c/.h`等业务界面 |
| `examples/nrf54LM20B/demo/dzbj/demo/inc/`、`demo/src/` | 独立演示入口及模块；`sqspi_test/`存放现有sQSPI硬件测试，按模式显式选择 |
| `examples/nrf54LM20B/demo/dzbj/driver/inc/` | 项目级适配声明，例如`sdk_lvgl.h`；不重复存放SDK公共API或硬件接线定义 |
| `examples/nrf54LM20B/demo/dzbj/src/lvgl_port/` | `sdk_lvgl.c`负责flush、输入read、缓冲区和LVGL注册；`lv_conf.h`集中管理项目图形配置 |
| `examples/nrf54LM20B/demo/dzbj/src/lvgl_port/generated/` | GUI Guider生成代码、字体及开机图片；业务修改放在`src/ui/` |
| `examples/nrf54LM20B/demo/dzbj/src/lvgl_port/watch_earth_2015/` | 现有表盘资源/实现，按产品配置选择 |
| `examples/nrf54LM20B/demo/dzbj/boards/` | 板级overlay，维护引脚、总线及设备实例 |
| `examples/nrf54LM20B/demo/dzbj/tests/` | `sdk/`验证公共接口和时间逻辑，`display/`验证像素及错误路径，`trial_ui/`验证交互；按需要迁移现有`host_test.c`和`run_host_test.py` |
| `examples/nrf54LM20B/demo/dzbj/docs/` | 产品操作、硬件调试和项目交接记录；现有`project_memory.md`等文档的归档位置在迁移时落实 |

## 4. 调用方向与职责边界

```text
Zephyr启动 → component/kernel/core/main.c
  ├─ sdk_init：基础能力、器件初始化及可用状态
  └─ 编译时选中的用户入口
      ├─ app：LVGL适配、开机图、主页和交互
      └─ demo：当前示例需要的SDK能力或底层测试接口

examples/nrf54LM20B/demo/dzbj/app 或 demo
        ↓
公共API / 项目LVGL适配
        ↓
component/kernel/opensdk_api/src
        ↓
component/driver + component/kernel/port/zephyr
        ↓
NCS / Zephyr API、设备树与Nordic驱动
```

- `sdk_init()`不创建产品页面、不选择开机图片；独立sQSPI测试按需初始化，避免重复占用同一外设。
- 公共头文件不暴露LVGL类型或Zephyr设备结构。LVGL类型留在图形适配/UI层，Zephyr类型留在内部实现。
- `src/lvgl_port/`是项目图形适配层；`component/driver/`是硬件驱动层。显示和触摸器件驱动均不注册LVGL设备。
- 首版沿用现有UI线程处理LVGL；后台采样通过队列或状态交给UI。触摸事件须明确唯一消费者，避免LVGL和测试抢同一队列。
- `sdk_time.c`通过SDK单调时钟实现手动本地日期时间及日历计算，不宣称具有RTC、自动校时或断电保持能力。

## 5. NCS源码、工具链与升级约定

1. **版本并存**：`component/basePkg/ncs/v3.4.0/`对应当前使用的版本，不代表最新版本。后续版本使用新的同级目录，不覆盖已验证版本。
2. **完整west工作区**：每个版本由west管理其manifest及导入的模块；`.west/`由west初始化时建立，不手工创建空配置。`nrf/west.yml`、其导入关系和项目revision共同决定源码版本。
3. **可复现基线**：仅目录名不足以标识精确版本；实际集成时记录NCS/Zephyr提交、冻结后的完整manifest、工具链标识、目标板及项目配置。来源包含自定义后缀或本地补丁时也需记录。
4. **工具链独立匹配**：工具链放在`tools/toolchain/`对应版本位置，或通过明确配置引用现有安装。构建脚本应从选定SDK推导`ZEPHYR_BASE`并选定匹配工具链，避免继续写死原来的绝对路径。
5. **上游与自有源码分离**：NCS原始源码放`basePkg`；公共API、Zephyr适配、器件驱动和产品代码放各自目录。必要的上游补丁需记录基线与应用方式，不依赖未记录的手工改动。
6. **第三方依赖唯一**：外挂LVGL与NCS自带LVGL只能启用一份；核对版本、`lv_conf.h`、Kconfig和包含路径，避免重复符号与ABI不一致。
7. **升级流程**：保留旧基线 → 核对目标版本及工具链 → 获取独立west工作区 → 迁移设备树/Kconfig/API → 使用独立构建目录执行干净构建 → 完成上板验证 → 确认后切换默认版本。
8. **验证与回退**：升级至少覆盖显示32MHz、背光、触摸采样与错误恢复、LVGL交互、手动时间及资源占用。记录新旧产物和配置；回退时同时选择旧NCS、匹配工具链及项目版本。

当前NCS安装在`/home/rogen/ncs/v3.4.0/`，工具链在`/home/rogen/ncs/toolchains/fbf7391cab/`。本方案仅预留新位置；尚未复制、下载、链接或更新这些内容。

## 6. 现有项目的迁移关系

以下是工程整体迁入后的组件拆分计划，尚未执行。表中“当前”路径相对`examples/nrf54LM20B/demo/dzbj/`，目标路径相对`open_sdk/`。

| 当前文件或目录 | 目标位置或拆分方式 |
| --- | --- |
| `src/main.c` | Zephyr薄入口到`component/kernel/core/main.c`；产品流程到`examples/nrf54LM20B/demo/dzbj/src/user_main.c` |
| `src/display/gc9b72.c/.h` | 硬件到`component/driver/lcd/`；公共API到`component/kernel/lierda_api/liot_lcd/liot_lcd.c`；LVGL适配到项目`src/lvgl_port/` |
| `src/touch/bl6178.c/.h` | 采样和解析到`component/driver/tp/bl6178/`；公共状态到`component/kernel/opensdk_api/src/sdk_touch.c`；LVGL输入回调到项目图形适配层 |
| `src/ui/trial_ui.c/.h` | `examples/nrf54LM20B/demo/dzbj/src/ui/`，改用SDK公共接口 |
| `src/ui/watch_clock.c/.h` | 日历及走时整合到`component/kernel/opensdk_api/src/sdk_time.c`，公共声明放`inc/opensdk/sdk_time.h`，只保留一套时钟状态 |
| `src/sqspi_test.c/.h` | 项目`demo/src/sqspi_test/`，由独立示例入口调用 |
| `lvgl/` | `component/thirdparty/lvgl/`，确认与NCS的依赖选择后迁移 |
| `generated/`、`watch_earth_2015/`、`lv_conf.h` | 项目`src/lvgl_port/`下对应位置 |
| `boards/`、`prj.conf`、应用Kconfig | 项目目录及其`boards/`；SDK公共开关另由共享规则接入 |
| `build.sh`、`CMakeLists.txt` | 拆分工作区公共规则和项目构建入口，显式选择SDK/工具链，不复制旧绝对路径 |
| `tests/` | `examples/nrf54LM20B/demo/dzbj/tests/`，适配包含路径并保留有价值的用例 |
| 项目调试及交接文档 | 归入项目`docs/`；SDK通用文档归工作区`docs/`，迁移后核对文档链接 |

迁移完成一个模块后移除旧实现的构建引用，避免新旧同名模块同时链接。原有Git历史随项目保留，可用于对照迁移前实现；原路径不再保留一份工程。迁移前构建目录归档至`gccout/dzbj_demo/pre_migration_build/`，其绝对路径缓存不可用于新位置构建。

## 7. 构建与扩展注意事项

- **入口唯一**：应用和独立示例通过Kconfig选择，只链接一个用户入口及一个Zephyr `main()`。SDK不另建一套启动和内存初始化流程。
- **显式源码清单**：CMake明确列出源码和资源；关闭组件同时移除依赖，不递归扫描所有demo、测试及NCS版本目录。
- **接口契约明确**：实现前记录参数单位、错误码、超时、调用线程、缓冲区所有权及同步/异步行为。OS层先封装当前实际需要的最小能力。
- **板级配置统一**：引脚和设备实例以overlay为准，不在多个头文件中重复定义，不复制Cat.1引脚号和内存地址。
- **初始化可诊断**：保留具体错误及组件状态；读取失败不能报告设备成功就绪。显示可用、触摸不可用时由应用决定降级行为。
- **输入状态明确**：区分DOWN/MOVE/UP、无点、无效帧及I²C错误；不要用坐标钳位掩盖解析错误。
- **保持硬件基线**：保留已验证的显示32MHz及现有分块策略，不照搬参考工程的51MHz、全屏双缓冲或50KB图形任务栈；升级后重新核算RAM、Flash及栈。
- **触摸固件单独管理**：用户已确认此前漂移源于排线；更新后不可用可能涉及固件匹配，尚未确认。首版不自动升级，不因显示芯片型号一致而认定触摸固件匹配。
- **生成代码与业务分离**：GUI Guider资源保留在`generated/`，持续维护的业务放在`src/ui/`，避免再生成覆盖修改。
- **预留不等于启用**：OTA、TTS等空目录不参与首版构建；增加功能时再确定API、依赖、配置和验证方法。

## 8. 后续实现顺序

1. 明确NCS源码获取方式、精确基线和工具链选择，建立项目CMake/Kconfig与构建入口。
2. 建立公共类型、错误码、日志、最小OS适配及SDK初始化状态管理。
3. 拆分GC9B72驱动和项目LVGL显示适配，对照现有画面验证。
4. 拆分BL6178驱动和输入适配；触摸硬件/固件问题独立跟踪，不通过重构掩盖。
5. 整合软件时钟，迁移开机图片、主页及手动时间设置；迁移独立sQSPI示例。
6. 适配现有测试，补齐API与移植文档，分别完成本机验证及上板验收，再验证NCS版本切换流程。

每一步保持可构建、可对照，避免同时改变目录、总线时序、坐标映射及界面行为。

## 9. 当前迁入方式与构建入口

- 工程与Git仓库一起迁入`examples/nrf54LM20B/demo/dzbj/`；暂未将SDK源码拆分到`component/`，也未改变业务和器件逻辑。
- 执行`examples/nrf54LM20B/demo/dzbj/build.sh`，脚本根据自身位置查找项目和OpenSDK根目录，可从任意工作目录启动。
- 默认使用NCS `v3.4.0`、工具链`fbf7391cab`；优先选择OpenSDK内完整安装，预留目录为空时使用`~/ncs/`下的已有安装。支持`NCS_BASE`、`TOOLCHAIN_BASE`、`VENV_DIR`显式覆盖路径。
- 构建输出为`gccout/demo_dzbj/v3.4.0/build/`，完整日志为同级`build.log`；每次执行pristine构建，避免使用旧绝对路径缓存。
- 后续按第8节逐项实施组件拆分；当前可构建的工程迁入不代表分层框架已经全部完成。

## 10. 统一Git仓库

- 仓库根目录为`open_sdk/`，主分支为`master`。`component/`、`examples/`、配置、规则及项目工具均由同一仓库管理，不使用子仓库。
- 原dzbj_demo提交历史和提交号原样保留；当前文件路径在原路径前增加`examples/nrf54LM20B/demo/dzbj/`。迁移前历史仍使用当时的根目录布局，跨目录历史可通过`git log --follow -- <文件路径>`查看。
- `gccout/`、本机NCS工作区和工具链安装由根`.gitignore`排除。空目标目录使用`.gitkeep`保留；NCS精确基线和工具链对应关系在实际集成时另行记录。
- 仓库根目录调整不改变现有编译入口和业务源码；目录迁移及构建适配统一提交到`master`，后续在本仓库根目录维护。

## 11. 组件归位实施状态（2026-10-16）

驱动已进入`component/driver/lcd`及`tp/bl6178`，LVGL核心进入`component/thirdparty/lvgl`；软件时钟进入`component/kernel/opensdk_api`，当前保留`watch_clock_*`接口。

唯一Zephyr入口已进入`component/kernel/core/main.c`，编译时选择项目`src/user_main.c`或`demo/src/user_main.c`。产品UI、LVGL适配和生成资源已进入本方案对应目录，旧`src/`目录退出构建。

本轮实际使用CMake/Kconfig接入组件，根Makefile只提供构建和测试命令；未复制Cat.1构建系统。LVGL类型已从显示/触摸驱动移除，但Zephyr总线适配、SDK统一服务及初始化状态管理仍待后续实施。

较早章节中的“保留原布局”“尚未拆分”为当时状态；当前实际位置和验收结果以[组件迁移记录](../../../../../docs/COMPONENT_MIGRATION.md)为准。

## 12. 硬件目录归档（2026-10-17）

按用户要求，项目整体放在`examples/nrf54LM20B/demo/dzbj/`，共享组件仍在根`component/`。目录树和当前使用路径已同步；早期交接记录中的旧路径仅代表当时位置。构建输出继续使用`gccout/demo_dzbj/`，烧录脚本保持按输出目录选取产物。
