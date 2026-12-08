# OpenSDK 工程介绍与目录规范

更新日期：2026-10-21。适用于当前仓库；本文说明目录职责和使用约定，不代表所有预留组件已实现。

关联文档：[Git 提交规范](GIT_COMMIT_RULES.md)、[编译环境与依赖安装](BUILD_ENVIRONMENT.md)。

## 1. 工程定位与入口

OpenSDK 在同一个 Git 仓库维护公共接口、硬件驱动、第三方组件和板级例程，不使用嵌套仓库或 submodule。
当前平台是 nRF54L / Zephyr，既有 `master` 分支保留，当前开发分支为 `open_sdk`。

应用使用 NCS 的 Zephyr 构建系统；根 Makefile 和各例程脚本只提供统一入口，不替代 CMake、Kconfig、设备树及 sysbuild。NCS 和工具链推荐独立安装，通过路径和版本记录与工程关联。

在仓库根目录执行：

| 命令 | 用途 | 默认输出目录 |
| --- | --- | --- |
| `make build` / `make app` | dzbj 手表及图片菜单 | `gccout/demo_dzbj/v3.4.0/build` |
| `make lcd` / `make demo_lcd` | 独立 LCD 动画/图像传输测试，模式以 prj.conf 为准 | `gccout/demo_lcd/v3.4.0/build` |
| `make lcd-bench` | 独立基础刷屏测速配置 | `gccout/demo_lcd/v3.4.0/benchmark` |
| `make sqspi` | 独立 sQSPI 事务诊断 | `gccout/demo_sqspi/v3.4.0/build` |
| `make aliro` | Matter + Aliro，多镜像 sysbuild | `gccout/demo_aliro/v3.4.0/build` |
| `make test` | 已保留的组件完整性/电脑端验证 | 临时目录，由测试脚本管理 |
| `make help` | 查看当前命令 | 无 |

默认增量编译。需要时使用 `make lcd PRISTINE=always` 等命令，或在例程目录执行 `./build.sh -p always`。源码目录搬移、板型/工具链改变或恢复缓存中的配置覆盖时，需要一次重新配置或干净构建。

## 2. 根目录职责

```text
open_sdk/
├── component/    # 公共接口、驱动和第三方组件
├── examples/     # 按硬件归档的例程、产品配置和板卡资料
├── config/       # SDK 级公共配置预留
├── rules/        # 开发规范、环境说明及公共 CMake 规则
├── tools/        # 构建环境辅助脚本与工具预留
├── docs/         # SDK 架构、接口、移植和历史文档
├── gccout/       # 本机构建产物，Git 忽略
├── Makefile      # 常用构建和测试入口
├── README.md     # 仓库导航
└── .gitignore    # 统一忽略规则
```

| 位置 | 作用和用法 |
| --- | --- |
| `.git/` | Git 内部数据，由 Git 管理；不复制到组件或例程内 |
| `.gitignore` | 统一排除 gccout、缓存、本地 NCS/工具链内容等；新增例程优先复用根规则 |
| `component/` | 多例程共享的实现；不能混入某个产品的页面、main 或固定业务策略 |
| `examples/` | 产品入口、硬件选择、设备树、应用配置和演示资源 |
| `config/` | 当前仅预留，不是已经运行的 INI/引脚生成系统；没有实际消费者时不新增第二套配置 |
| `rules/` | 本规范、Git/环境规范和公共构建兼容规则；此处不是应用源码目录 |
| `tools/` | 维护构建环境等可执行辅助逻辑；安装内容与脚本区分管理 |
| `docs/` | 面向整个 SDK 的说明；例程特有说明放回例程 doc/docs |
| `gccout/` | ELF、HEX、BIN、CMake/Ninja 缓存、生成源码和日志，不提交 Git |

## 3. component 的分类

| 目录 | 内容与用途 | 维护边界 |
| --- | --- | --- |
| `kernel/core/` | 已有共享 Zephyr main，供显示/sQSPI 例程调用 user_main | Aliro 有自己的 main，不重复链接此入口 |
| `kernel/lierda_api/` | LCD 公共接口和软件时间接口 | 面向调用方的类型、配置、句柄、参数检查和服务实现 |
| `kernel/port/zephyr/` | LCD 的 MSPI/GPIO/PWM/PM 及 64MHz 适配 | 封装平台操作，不混入具体页面或面板初始化表 |
| `kernel/include/` | 内部声明预留 | 不把应用私有头文件放在这里 |
| `driver/lcd/` | 统一驱动侧头、GC9B72 操作表和器件协议、组件验证 | 器件命令和像素格式属于驱动；新屏按操作表接入 |
| `driver/tp/bl6178/` | BL6178 运行态驱动 | I2C、复位、中断、坐标帧；当前不自动更新触摸固件 |
| `thirdparty/lvgl/` | 外置 LVGL 8.3.10 | 保留上游来源；应用配置和回调适配在例程 |
| `thirdparty/aliro/` | 完整 Aliro 目录及 OpenSDK 集成 | applications/subsys/lib 等保留原结构；新增适配放 opensdk |
| `basePkg/ncs/` | NCS 安装位置预留，源码未纳入仓库 | 当前默认复用外部 NCS，不能把占位目录当作已安装 SDK |
| `precfg/` | 配置组件预留 | 引脚使用设备树，功能使用 Kconfig；确有需求后再实现公共配置逻辑 |
| `ota/`、`secboot/` | 预留 | 当前 Aliro 的升级/签名依赖 NCS/MCUboot/sysbuild，不能据目录存在声称这里已实现 |
| `presetfile/`、`tts/` | 预留 | 文件系统镜像、语音资源等未来能力，当前无公共实现 |

组件允许按用途保留公共头目录；应用 .c/.h 同目录的约定，不要求第三方原工程或公共驱动一律取消 inc。

Aliro 当前结构：

```text
component/thirdparty/aliro/
├── applications/    # 三套原始应用源码，不会自动加入当前 demo
├── subsys/          # 公共服务及已有适配修改
├── lib/aliro/       # 核心预编译库及配套头文件
├── drivers/         # NFC、PAL 等
├── include/、dts/、cmake/、snippets/、zephyr/
├── docs/、scripts/、tests/等
└── opensdk/         # 新增公共接口、集成代码、Matter 后端和验证
```

`demo_aliro` 单独调用该模块。各应用有独立入口，不能递归收集全部 applications 的源码同时链接。详见 [Aliro 来源与边界](../component/thirdparty/aliro/opensdk/SOURCE.md)。

## 4. examples 的分类

| 目录 | 作用和用法 |
| --- | --- |
| `nrf54LM20B/board_doc/` | DK 原理图、BOM 等硬件资料 |
| `nrf54LM20B/demo/dzbj/` | LVGL 手表及图片菜单；配置控制自动轮播或手动操作 |
| `nrf54LM20B/demo/lcd/` | 无 LVGL 的动画、全屏图像和刷屏速度测试；模式由 prj.conf 选择 |
| `nrf54LM20B/demo/sqspi/` | 独立 sQSPI 总线事务诊断，频率由配置选择 |
| `nrf54LM20B/demo/codec/` | 音频编解码器相关例程目录；docs 保存芯片及转接板资料 |
| `nrf54LM20B/driver/`、`test/` | 硬件专属适配和测试目录；跨硬件共享的驱动放在 component |
| `nrf54L15-DK/demo/demo_aliro/` | Matter + Aliro 产品入口，维护独立 main、板级配置和 sysbuild |
| `nrf54L15-DK/board_doc/` | 开发板原理图、引脚和硬件参考资料 |
| `LSD_SIP/board_doc/` | BADGE 原理图及 LM20B 外设引脚对照；接线与 DK 不同 |
| `LSD_SIP/demo/` | 按 SIP 硬件组织的应用例程目录 |

新例程遵循现有结构，非必要不再嵌套 app/demo/driver 多套入口：

```text
examples/<硬件>/demo/<例程>/
├── src/             # 应用源码、同目录头文件；必要时细分 ui、lvgl_port
├── boards/          # 与该例程相关的 overlay/板级配置
├── doc/             # 新例程统一使用 doc；既有 docs 暂保留以免反复搬移
│   └── demo_<名称>.md
├── assets/          # 有资源时建立，保存图片、字体等
├── CMakeLists.txt
├── Kconfig
├── prj.conf
├── build.sh
└── download.sh
```

Aliro 的 sysbuild 等专用结构保留；第三方生成资源按来源维护。空目录不代表功能完成；`.gitkeep` 只用于确需跟踪的预留目录，有实际文件后可以删除。

## 5. 配置和调用边界

| 内容 | 放置位置 |
| --- | --- |
| 外设引脚、pinctrl、总线实例 | 例程 boards/ 中的设备树 overlay |
| 可选功能、参数范围和默认值 | 所属组件或例程的 Kconfig |
| 例程启用哪些功能 | 例程 prj.conf |
| 本应用选择哪块屏幕及初始化参数 | 应用 src/lcd_board.c |
| 公共接口实现 | kernel/lierda_api |
| 寄存器和器件帧协议 | component/driver |
| 平台底层操作 | kernel/port/zephyr 或对应第三方平台适配 |
| 页面、按钮和导航 | 例程 src/ui |
| 图片、字体 | 例程 assets；不要放入硬件驱动 |

LCD 链路：应用/LVGL → 公共 LCD API → 器件操作表 → GC9B72 协议 → Zephyr 平台传输。接口和扩展示例见 [LCD 设备接口](../docs/LCD_DEVICE_API.md)。

NCS 启动、系统内存、原生驱动和链接机制由上游管理，不复制 Cat.1 的启动代码重复初始化 Zephyr。

## 6. tools、rules 和安装目录

- `tools/build/environment.sh`：Aliro 使用的构建环境选择、PATH、Python 包和动态库路径设置；显示系列脚本目前在 dzbj/build.sh 中维护对应环境，lcd/sqspi 复用该入口。
- `tools/precfg/`：生成工具预留，当前无可执行配置生成器。
- `tools/toolchain/`：本地工具链安装预留，安装内容不提交。
- `rules/ncs_kconfig_cache.cmake`：清理 NCS 派生加密配置字符串的特定错误缓存，不清除有效用户配置。
- `component/basePkg/ncs/toolchain/`：历史占位，现有脚本不从该目录自动寻找工具链；以 BUILD_ENVIRONMENT.md 的查找顺序为准。

当前没有自动安装/升级 NCS 的 setup 脚本。本轮文档不代表已实现该工具。

## 7. 文档和产物维护

- 本规则目录保存工程规范、提交规范和安装指南。
- 根 docs 保存 SDK 架构、公共 API、移植及历史资料；历史记录注明日期，不当作当前运行说明。
- dzbj 的例程说明与问题记录分别为 [demo_dzbj.md](../examples/nrf54LM20B/demo/dzbj/docs/demo_dzbj.md)、[project_memory.md](../examples/nrf54LM20B/demo/dzbj/docs/project_memory.md)。
- LCD/sQSPI 使用说明分别为 [demo_lcd.md](../examples/nrf54LM20B/demo/lcd/doc/demo_lcd.md)、[demo_sqspi.md](../examples/nrf54LM20B/demo/sqspi/doc/demo_sqspi.md)。
- 构建产物统一位于 gccout；不要在 src、component 或文档目录保存本机编译缓存和新生成的烧录文件。
- 第三方包随附的预编译库、固件资源和参考文档属于来源交付内容，按清单、许可和版本维护，不能与本机新生成产物混为一类删除。

## 8. 组件连接与分层统一模板

本节规定自有组件新增或重构时的职责边界。图中的 `<模块>`、`<器件>` 是占位名称，不代表需要建立同名目录或文件。此模板不表示现有组件已全部完成重构，也不要求纯软件组件建立硬件驱动和平台层。

### 8.1 分层图

```mermaid
flowchart TB
    subgraph APP[应用层：examples]
        BUSINESS[业务逻辑／用户交互]
        SELECT[板级组装：选择器件及初始化参数]
    end

    subgraph API[功能接口层：kernel/lierda_api]
        PUBLIC[liot_模块.h：公共类型与函数]
        SERVICE[liot_模块.c：参数校验、状态与功能流程]
        PUBLIC --> SERVICE
    end

    subgraph DRIVER[器件驱动层：component/driver]
        DEVICE[器件对象与操作表]
        PROTOCOL[器件初始化、寄存器与数据协议]
        DEVICE --> PROTOCOL
    end

    subgraph PORT[平台适配层：kernel/port/zephyr]
        CONTRACT[liot_模块_port.h：内部传输契约]
        BACKEND[liot_模块_port.c：Zephyr 平台实现]
        CONTRACT --> BACKEND
    end

    NATIVE[Zephyr／Nordic 原生驱动]
    HW[硬件：总线、GPIO、目标器件]
    DTS[设备树：引脚、总线实例、地址及供电连接]

    BUSINESS --> PUBLIC
    SELECT -->|将选定的器件对象交给功能层| SERVICE
    SERVICE -->|通过操作表调用| DEVICE
    PROTOCOL -->|传输命令和数据| CONTRACT
    SERVICE -->|按需执行供电、启停等平台操作| CONTRACT
    BACKEND --> NATIVE
    NATIVE --> HW
    DTS -.构建时提供硬件描述.-> BACKEND
    DTS -.构建时配置设备.-> NATIVE
```

实线表示调用或对象传递，虚线表示构建时配置。设备树不是运行时的一层函数调用；Kconfig、CMake 也分别负责功能选择和编译连接。纯软件服务可以只包含应用层与功能接口层；第三方组件保留其原有平台抽象，通过所属适配目录接入。

### 8.2 各层的职责与文件归属

| 层 | 典型文件位置 | 负责内容 | 对外边界 |
| --- | --- | --- | --- |
| 应用层 | `examples/<硬件>/demo/<例程>/src/` | 业务流程、选择使用的器件、提供初始化参数 | 调用公共功能 API，不读取功能层私有状态 |
| 功能接口层 | `component/kernel/lierda_api/liot_<模块>/liot_<模块>.h/.c` | 公共类型和函数、参数校验、状态、生命周期及功能流程 | 公共头文件不暴露 Zephyr 类型、总线实现或私有结构 |
| 器件驱动层 | `component/driver/<类别>/` | 芯片寄存器、初始化时序、命令、帧协议和器件能力 | 提供器件操作入口，通过平台接口完成硬件传输 |
| 平台适配层 | `component/kernel/port/zephyr/liot_<模块>_port.h/.c` | 总线传输、GPIO、时钟、供电、DMA、互斥、延时及平台资源管理 | 接收明确的配置和数据，不解析功能层私有句柄 |
| 原生驱动层 | 外部 NCS／Zephyr SDK | 外设控制器、内核和 SoC 底层操作 | 由 SDK 管理，不复制进自有组件重复实现 |
| 板级描述 | 例程 `boards/` 下的 overlay | 引脚、外设实例、器件地址、电源连接等 | 平台层按设备树获取，其他层不重复硬编码引脚 |

操作表及其器件描述类型需要供功能层和器件实现共同使用。若初始化 API 允许应用显式选择器件，可公开稳定的器件描述类型或提供独立声明头；器件寄存器、平台细节及功能层私有状态不因此成为公共接口。

### 8.2.1 新增和修改代码的格式与命名

控制语句和函数的大括号单独占行；`if` / `else` 的语句体必须换行并使用大括号，即使只有一条语句也不写在条件后同一行。文件、公共函数及文件内辅助函数和状态使用一致的模块前缀，例如 `liot_cdc_acm.c` 对应 `liot_cdc_acm_*`，`liot_cdc_acm_port.c` 对应 `liot_cdc_acm_port_*`。结构体字段、局部变量及 SDK 指定的回调成员名按其语义命名。现有第三方源码不整体重新排版。

CDC ACM 与 LOG 共用传输：`lierda_api/liot_log` 处理等级与格式，`driver/cdc_acm` 提供通用收发及 TX 队列，`port/zephyr/liot_cdc_acm_port` 封装 USB 和平台资源。Zephyr 日志 backend 属于 `liot_log` 功能层；不再为 LOG 增设一套 driver 或 port。详见 [CDC ACM 接入说明](../component/driver/cdc_acm/README.md)。

### 8.3 工程如何连接各层

**固定规则：器件驱动的声明和选择沿用现有 LCD 机制，不得另建头文件切换方式。** 对采用设备操作表的组件，公共 `liot_<模块>.h` 定义 `Device_func_t`、`Device_info_t`、包含 `.func/.info` 的设备类型，以及展开为 `extern const` 的 `LIOT_ADD_*` 声明宏；器件 `.c` 定义全局常量设备对象，具体函数可保持 `static`；板级源码使用声明宏并将对象地址写入初始化配置。切换器件只调整板级选择及必要的构建源码、硬件配置，不修改公共头文件，不增设芯片专用选择头文件。`driver/<类别>/inc/liot_<模块>Dev.h` 只提供器件实现需要的传输与参数访问契约，不另设一套驱动创建／注册方式。

例如 Codec 使用 `LIOT_ADD_CODEC(liot_es8375_dev)` 声明对象，并通过 `config.codecDev = &liot_es8375_dev` 选择，与 LCD 的 `LIOT_ADD_DISPLAY(...)` 和 `config.lcdDev` 一致。当前 Codec 仅完成头文件声明，器件对象及其函数尚未实现；声明宏不构成自动注册。

1. **构建接入**：CMake 按功能配置显式加入功能层、所选器件实现和平台实现，设置各自需要的头文件路径。只有声明而未链接实现，功能不会自动生效。
2. **板级描述**：overlay 指定实际硬件连接。设备树中存在节点不等于已经有对应绑定、驱动或应用调用。
3. **器件选择**：器件实现提供包含能力信息和函数指针的设备对象；板级组装代码将所选对象交给功能层初始化。固定器件组件也可采用明确的直接调用，无需为了形式统一强制引入操作表。
4. **功能调用**：应用调用 `liot_<模块>_*()`；功能层检查参数和状态，通过器件操作表执行具体功能；器件协议通过 `liot_<模块>_port_*()` 请求传输。
5. **平台执行**：平台层使用设备树定位控制器和资源，调用 Zephyr 接口。传输结果逐层返回，功能层据此更新状态，不能把失败当作成功。

函数指针连接示意如下，仅说明形式，不是可直接编译的完整接口：

```c
/* 器件实现文件：具体函数保持文件内可见。 */
static int chip_init(/* 必要参数 */);
static int chip_transfer(/* 必要参数 */);

/* 对外可见的器件对象保存函数地址。 */
const device_descriptor_t chip_device = {
    .ops = {
        .init = chip_init,
        .transfer = chip_transfer,
    },
};

/* 板级组装：声明并选择对象。 */
extern const device_descriptor_t chip_device;
/* config.device = &chip_device; */

/* 功能层：经所选对象调用具体实现。 */
/* config.device->ops.init(...); */
```

这里公开的是器件对象，具体函数可以继续使用 `static`；通过函数指针调用不要求将所有函数改成全局符号。`extern` 或展开为 `extern` 的宏只表示声明，不能称为自动注册。只有明确实现了注册函数、链接段收集等流程时，才称为运行时注册或自动发现。

器件操作表与事件回调用途不同：前者回答“功能层调用哪一种器件实现”，后者通知“某个事件已经发生”。需要事件通知时，独立定义回调类型、用户上下文、注册与注销方式，并注明回调执行线程／中断上下文、数据有效期及允许调用的 API；不要求每个组件都提供回调。

### 8.4 平台接口只接收必要信息

功能层可以保存完整配置和状态，但平台层只接收本次操作需要的配置、命令与数据。例如需要设置通信频率时，功能层传入频率或平台配置结构；平台层不通过功能句柄逐级读取其内部配置。

```text
应避免：功能层传整个功能句柄 → 平台层打开句柄 → 读取功能层私有成员
约定：  功能层检查状态并取出参数 → 平台接口接收必要参数 → 执行硬件操作
```

平台层可以拥有自己的不透明句柄，用于管理控制器、DMA 和锁等资源；该句柄与功能层句柄分别管理各自状态。接口注释须明确单位、错误返回、线程限制、超时、缓冲区所有权，以及同步／异步完成的含义。

### 8.5 内部头文件的使用规则

- 应用需要的声明放在公共 `liot_<模块>.h`，平台适配契约放在 `liot_<模块>_port.h`；不将两者混放进一个通用 `internal.h`。
- 只被一个 `.c` 使用的结构、常量和辅助函数留在该 `.c` 中；可使用 `static` 的符号保持文件内可见。
- 同一模块的多个 `.c` 确实需要共享私有类型或声明时，才建立 `liot_<模块>_internal.h`，并在文件中说明使用者和用途；不因为其他模块存在该文件就机械添加。
- 内部头文件不得成为跨层读取私有状态的通道。功能层内部结构不通过该头文件暴露给应用或平台层；共享需求应先检查是否可以通过已有接口和明确参数解决。
- 公共和私有头文件的包含范围通过构建配置控制。既有模块若仍共享功能层私有结构，应作为重构项记录；补充本规范不代表相关实现已经修改。
