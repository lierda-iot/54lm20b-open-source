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
