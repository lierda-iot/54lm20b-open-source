# Aliro Demo 分类与迁移计划

> 2026-10-21 更新：用户确认保留原工程完整目录结构。Aliro 已统一到 `component/thirdparty/aliro/`，恢复 `applications/`、`subsys/`、`lib/` 等目录，新增适配集中到 `opensdk/`。当前来源和构建边界以 [适配说明](../component/thirdparty/aliro/opensdk/SOURCE.md) 为准。以下 component/aliro、runtime 等路径为此前迁移历史。

初版方案日期：2026-10-17。2026-10-19 已完成首版迁移和编译验证；原方案保留，实际落地情况见第 8 节。硬件验收待上板。

源目录：`/home/rogen/zephyrproject/Aliro_demo`。
目标应用：`examples/nrf54L15-DK/demo/demo_aliro/`，路径大小写按用户要求保留。
用户已确认以现有构建记录中的 Matter + Aliro 应用为首版基线；纯 Aliro 应用作为后续可选产品。
原工程保留，采用复制、分类归位方式接入 OpenSDK，不携带嵌套 Git 仓库。

## 1. 已核实的基线

- 实际源码仓库为 `ncs-door-lock-and-access-control/`，分支 `linuxBranch`，提交 `8798ff8cb56329632dd5c49646e838f76167d95a`。
- 三个应用分别为 `applications/aliro-access-control-app`、`applications/matter-aliro-door-lock-app` 和 `applications/matter-door-lock-app`。它们不是需要同时链接的三个库。
- `build/matter_aliro/build_info.yml` 记录板型 `nrf54l15dk/nrf54l15/cpuapp`，NCS `/home/rogen/ncs/v3.4.0`，工具链 `fbf7391cab`，使用 `west build --sysbuild`。
- `domains.yaml` 包含 `mcuboot`、`matter_factory_data`、`matter-aliro-door-lock-app`，烧录顺序也包含全部三者。
- 构建目录有历史 ELF/HEX；这证明存在历史构建产物，不代表当前源码或迁移后工程已经重新编译通过。
- 历史链接清单实际使用 `lib/aliro/bin/debug/cortex-m33/libaliro_ble.a`。
- 历史配置使用 ST25R500 NFC、MK8000 UWB、Matter 和 MCUboot。Qorvo QM35 是另一条可选 UWB 路径。
- 当前外部 NCS：nrf `99553055607b2e9885fbc80ccd11fa9da81c2df0`；Zephyr `bf801e4e3d19e1ffa76164346480cb7734dd2800`；Matter `1206d45da3271670e676f2371670a30154d4429e`。迁移时应冻结完整 west manifest，而不只记录版本标签。

## 2. 原始文件结构与分类

```text
Aliro_demo/
├── .west/config                          west 工作区定位信息
├── .vscode/                              本机编辑器设置
├── build/matter_aliro/                    历史 sysbuild 输出，约 613 MB
├── nrf/                                  未完成的本地仓库目录，不是实际构建所用 NCS
└── ncs-door-lock-and-access-control/
    ├── applications/
    │   ├── aliro-access-control-app/       纯 Aliro 产品示例
    │   ├── matter-aliro-door-lock-app/     当前基线产品示例
    │   └── matter-door-lock-app/           纯 Matter 产品示例
    ├── lib/
    │   ├── aliro/                         协议核心：公开头文件 + 预编译静态库
    │   └── qm35-aliro-sdk-main/            Qorvo 第三方 SDK，可选
    ├── subsys/                            Nordic 服务与本地修改的 UWB 支持
    ├── drivers/nfc/stm/                   ST RFAL + Zephyr 平台适配
    ├── drivers/samples/                   驱动测试应用
    ├── include/doorlock/                  共享工具与 BLE 服务声明
    ├── dts/bindings/                      NFC 等自定义设备树绑定
    ├── cmake/cddl.cmake                   CDDL → CBOR 代码生成规则
    ├── snippets/                          按需启用 UWB、DFU、NUS 等构建配置
    ├── zephyr/module.yml                  Zephyr module 注册入口
    ├── zephyr/patches/                    NCS/Matter/vendor1 补丁
    ├── scripts/                          证书工具及本地凭据文件
    ├── docs/、tests/                      文档与功能测试
    ├── output/                           已生成的发布/烧录文件
    └── west.yml                          外部依赖版本与可选依赖组
```

| 源位置 | 分类与作用 | 迁移策略 |
| --- | --- | --- |
| `lib/aliro/include/aliro/*.h` | 协议公共 API、数据类型、错误码、平台接口契约 | 与二进制库成套保留，不能换成其他版本头文件 |
| `lib/aliro/bin/{debug,release}/{cortex-m33,cortex-m4}/*.a` | 厂商协议静态库；M33 有普通版和 BLE 版，M4 只有普通版 | 存放到第三方组件，按 CPU/功能/调试配置选择一个，不能同时链接两种协议核心 |
| `lib/aliro/CMakeLists.txt`、`Kconfig` | 已有静态库导入与功能配置 | 复用并检查配置一致性；目前库类型由 `DOOR_LOCK_RELEASE` 选择，另有 `NCS_ALIRO_RELEASE`，应统一推导关系 |
| `applications/*/src/main.cpp` | 产品启动与初始化编排 | 留在 demo；保留唯一 `main()` |
| `applications/matter-aliro-door-lock-app/src/matter/` | Matter 初始化、任务、锁控制、时间同步、Cluster 回调 | 留在产品应用；ZAP 数据模型与生成文件也属于产品配置 |
| `applications/*/src/aliro/interface_impl/` | 协议回调：OS、定时器、互斥锁、加密、Reader、BLE/UWB、访问策略 | 按职责拆入 Aliro 组件；访问策略与凭据后端通过接口连接应用 |
| `applications/*/src/aliro/platform/` | 平台定时器、NFC 传输 | Aliro 平台适配；与协议核心分开 |
| `applications/*/src/aliro/access_manager/` | 门禁会话、授权策略和应用回调 | 可复用服务，允许产品注册授权回调 |
| `applications/*/src/aliro/storage/`、`kpersistent_manager/` | 密钥、凭据、持久化会话及访问文档 | 可复用存储服务；Matter 关联代码单独作为后端 |
| `applications/*/src/aliro/init.*`、`aliro_state_control.*` | 当前混合了协议启动、传输服务和配置状态 | 形成组件生命周期入口；Matter 配置条件通过后端/回调传入 |
| `applications/*/src/aliro/cli/` | 调试和配置 Shell | 按开关可选，不是协议必需部分 |
| `subsys/aliro/` | GATT、L2CAP、BLE 服务、工作队列、加密、Reader 存储、UWB 等 | Aliro 公共服务；Matter delegate 单独隔离 |
| `subsys/{ble_manager,advertising_arbiter,external_nvs,settings_utils}` | BLE 管理/广播仲裁/加密外部存储/配置辅助 | 作为运行时依赖复用，按实际 Kconfig 收集 |
| `subsys/matter_access`、`subsys/aliro/door_lock_delegate` | Matter 凭据管理及 Aliro Cluster 桥接 | 保留为可选 Matter 后端，不放入协议核心 |
| `subsys/{dfu_smp_service,nus_service,nfc_prop}` | DFU、串口服务及 NFC 辅助功能 | 保留可选能力，按首版配置启用 |
| `drivers/nfc/stm/RFAL/` | ST 第三方射频库和器件驱动 | 保留原始来源和许可，先不改内部目录布局 |
| `drivers/nfc/stm/{PAL,nfc_configs,include}` | RFAL 的 Zephyr SPI/GPIO/中断/定时器适配 | 与 RFAL 相邻保留；板级引脚仍由 demo overlay 决定 |
| `subsys/aliro/uwb/mk8000_impl/src/` | MK8000 UCI Host、数据包编解码、链表等 | 厂商风格源码与本地集成修改混合；先保留成套目录并记录来源，不直接认定全部为未修改第三方源码 |
| `mk8000_impl/plat/`、`uwb_impl.*`、`aliro_proto.*` | UART/工作线程平台适配、Aliro ↔ UCI 转换 | 组件的 MK8000 后端；其独立测试 `main.c` 不参与产品构建 |
| `lib/qm35-aliro-sdk-main/`、`qm35_impl/` | 可选 Qorvo SDK 与适配 | 首版 MK8000 不启用；后续作为独立可选模块引入 |
| 外部 NCS 的 Matter、Zephyr、mbedTLS/PSA、zcbor、MCUboot 等 | SDK 第三方依赖与运行环境 | 继续复用外部 NCS，不在组件中重复复制 |

## 3. “可调用库”的具体边界

协议核心已经是 `.a`，当前工作重点是把平台适配和公共服务从应用中抽离。
可复用单位应是一个 Zephyr module：公开头文件、预编译库、适配源码、Kconfig、CMake、设备树绑定和依赖契约共同组成。
组件不包含产品 `main()`、Matter endpoint 数据模型、按钮行为或固定板级引脚。

调用关系：

```text
demo_aliro：main / Matter 数据模型 / 产品策略
                  ↓ 生命周期 API、事件回调
OpenSDK Aliro 服务：会话、授权、存储、传输编排
                  ↓
厂商 Aliro 核心 .a + Aliro::Interface 平台接口实现
                  ↓
Zephyr OS、PSA、BLE、NFC RFAL、MK8000 UCI
```

拟提供 `opensdk/aliro.h`：初始化、启动、停止、状态查询、事件回调注册。
接口名可采用 `sdk_aliro_init/start/stop/get_state`，这是设计建议，当前尚未实现。
保留厂商 C++ API 供内部适配使用，普通产品通过薄封装调用；若需要 C 调用，使用 `extern "C"`、POD 参数与明确的生命周期约定。
配置与授权通过受控接口写入，不能让应用直接依赖存储键号和协议内部对象。
协议回调沿用串行工作队列；调用方收到的事件数据须明确有效期，不从 ISR 执行阻塞初始化或加密操作。

不承诺生成一个跨 MCU、跨 NCS 版本通用的 `libopensdk_aliro.a`。
适配库需要按目标板型、Kconfig、编译器及 SDK 编译，最终系统仍由 Zephyr 链接解决系统依赖。
若后续交付预编译适配库，应按 CPU/ABI/NCS/功能组合分别出包，并附依赖及配置清单。

## 4. 建议目标目录

```text
open_sdk/
├── component/
│   ├── thirdparty/
│   │   └── aliro/                         厂商核心：include/bin/CMakeLists/Kconfig/LICENSE
│   ├── aliro/                             新增可复用 Zephyr module
│   │   ├── zephyr/module.yml
│   │   ├── CMakeLists.txt、Kconfig
│   │   ├── include/opensdk/aliro.h         面向应用的入口
│   │   ├── include/doorlock/               迁移期内部共享头文件
│   │   ├── src/                           生命周期与薄封装
│   │   ├── runtime/                       原 subsys，首轮保留内部结构
│   │   ├── integration/                   原应用 src/aliro 公共部分，首轮保留相对结构
│   │   ├── backends/matter/               后续隔离 Matter 依赖
│   │   ├── drivers/nfc/stm/               RFAL/PAL/nfc_configs 成套保留
│   │   ├── dts/bindings/
│   │   ├── cmake/cddl.cmake
│   │   ├── snippets/
│   │   ├── patches/                       原补丁及应用状态说明
│   │   └── SOURCE.md、LICENSE             来源、版本、校验值、改动说明
│   └── basePkg/ncs/                       继续只保留依赖管理位置
├── examples/nrf54L15-DK/demo/demo_aliro/
│   ├── CMakeLists.txt、Kconfig
│   ├── prj.conf、prj_release.conf
│   ├── Kconfig*.defconfig、Kconfig.sysbuild
│   ├── sysbuild.conf、sysbuild.cmake
│   ├── sysbuild/                          MCUboot 等子镜像配置
│   ├── boards/nrf54l15dk_nrf54l15_cpuapp.overlay
│   ├── pm_static_nrf54l15dk_nrf54l15_cpuapp.yml
│   ├── src/main.cpp
│   ├── src/matter/                        首版保留原应用路径
│   ├── VERSION、sample.yaml
│   ├── build.sh、download.sh
│   └── README.md
├── tools/build/                          共享环境/构建/烧录入口，单镜像与 sysbuild 分模式
├── docs/ALIRO_MIGRATION_PLAN.md
└── gccout/demo_aliro/v3.4.0/{build,release}/
```

此目录为迁移计划，不表示文件已经生成。`component/aliro` 作为复杂服务组件单独维护，避免把所有协议适配塞入 `kernel`。
首轮优先维持供应商目录内的相对引用；源码进一步拆成 Matter 后端和器件公共驱动在基线构建通过后完成。

## 5. 实施顺序与依赖处理

1. **固定基线**：记录源提交、源码清单、静态库 SHA256、完整 west manifest 和工具链版本；使用新的独立输出目录复编现有 Matter + Aliro，确认当前源码可构建。
2. **复制和模块接入**：仅复制代码、构建配置、绑定、必要资源和许可；保留原工程。创建目标应用和组件模块，CMake 在 `find_package(Zephyr)` 之前注册模块；sysbuild 也要让子镜像看到所需 DTS/snippet 根目录。
3. **保持行为迁移**：将 `lib/aliro` 独立放置并导入；公共 `subsys`、应用 Aliro 集成代码、NFC 驱动进入组件；暂时保持内部目录层次，先修正全部 CMake/Kconfig/CDDL/include 相对路径并全量构建。
4. **形成组件入口**：把 Aliro 适配源码从 `target_sources(app ...)` 改为专用组件 target；保留 `src/matter/` 与产品 main，控制 target 头文件可见性，解决归档库之间及回调符号的链接关系。
5. **解开 Matter 反向依赖**：`time_utils_chip.cpp` 提供当前时间与 Last Known Good Time；增加可替换时间后端。`access_document_chip.cpp`、Matter delegate/凭据管理做桥接后端，不由纯协议服务硬引用。
6. **验收与记录**：全量编译、无修改增量编译、必要源码修改后的增量编译、签名及 factory data 产物检查、烧录命令预览；最后上板验证 NFC/BLE/UWB/Matter。编译通过与业务通过分别记录。

不能直接调用现有 `component/CMakeLists.txt` 或完整组件 Kconfig 来接入：它们当前会带入 watch 的 `main.c`，且 DISPLAY/TOUCH/LVGL 默认选择依赖 watch 配置。Aliro 应先独立注册模块，随后再统一 OpenSDK 组件选择机制。

依赖注意项：

- `zephyr/module.yml` 的 `cmake/kconfig/dts_root/snippet_root` 在新目录中均需有效，模块只注册一次。
- `src/matter/CMakeLists.txt` 用 `APPLICATION_CONFIG_DIR/src/matter/...` 查找 ZAP 文件；保留该布局可以减少无关改动。
- CBOR 代码由 `cmake/cddl.cmake` 生成，不能只复制 C/C++ 文件，也不能继续硬编码生成目标为错误的 `app` target。
- 当前 `lib/aliro` 有 6 个静态库，合计目录约 2.4 MB；M33 BLE debug 版约 566 KB。保留构建变体，链接时仅选择对应版本，检查 C++ ABI、枚举大小、浮点 ABI、日志和功能配置匹配。
- `west.yml` 将 QM35、extensions、vendor1 作为默认禁用组；当前 MK8000 配置不应无条件下载或启用它们。源内 QM35 SDK 的完整性和可选构建另行验收。
- 补丁目录不代表补丁已经应用。先对冻结 SDK 检查“已包含/可应用/冲突”，记录需要的补丁，不在构建脚本中自动修改共享 NCS。
- `.west`、嵌套 `.git`、613 MB 构建输出、`output/` 发布镜像、编辑器绝对路径不迁入组件。`scripts` 内的本地密钥文件不作为库源码复制；需要的工具和测试材料逐项保留。

## 6. 构建与烧录脚本约定

以下为初版脚本接口约定；已实现的调用方式及支持范围见目标应用 README：

```bash
cd /home/rogen/zephyrproject/open_sdk/examples/nrf54L15-DK/demo/demo_aliro
./build.sh                  # 默认增量构建，首次自动配置，实时输出并保存日志
./build.sh -p always        # 手动 pristine
./build.sh -- -DFILE_SUFFIX=release  # 应使用独立 release 输出目录
./download.sh --dry-run     # 只检查并展示 sysbuild 烧录命令
./download.sh              # 显式烧录全部所需镜像
```

脚本要求：

- 默认板型为 `nrf54l15dk/nrf54l15/cpuapp`，使用 `west build --sysbuild`，应用 image 名尽量保留 `matter-aliro-door-lock-app`。目录名可以是 `demo_aliro`，image 名变化则必须同步检查配置前缀及脚本。
- NCS/工具链/venv 延用 OpenSDK 环境变量覆盖方式，但共享脚本不能硬编码 nRF54LM20B 板型、watch 源路径或 `--no-sysbuild`。
- 初次迁移和路径变化执行一次 pristine，此后默认增量；保留 `PRISTINE=never/always/auto` 与 `-p` 参数，并透传 `--` 后 CMake 参数。
- 构建日志用 `tee` 实时显示，启用 `pipefail`，Ninja 显示步骤和百分比；不通过 `tail` 截断输出。
- debug/release、Matter/纯 Aliro 分开输出目录。命令行配置覆盖会缓存，不能依靠再次普通构建自动恢复 `prj.conf`。
- 建议根 Makefile 增加 `make aliro`、`make aliro PRISTINE=always`，不改变其他应用的默认板型。
- 下载从 sysbuild 根目录调用 `west flash --no-rebuild -d <build>`；检查 `domains.yaml`、各域 runners 和签名/工厂数据产物。不能只写主应用 `zephyr.hex`，也不能假定一定存在根 `merged.hex`。
- 支持 `--dry-run`、runner/调试器选择；不增加默认擦除或 recover 操作。

供脚本封装的构建命令模板（模块注册由应用 CMake/sysbuild 负责）：

```bash
west build --sysbuild \
  -b nrf54l15dk/nrf54l15/cpuapp \
  -s /home/rogen/zephyrproject/open_sdk/examples/nrf54L15-DK/demo/demo_aliro \
  -d /home/rogen/zephyrproject/open_sdk/gccout/demo_aliro/v3.4.0/build \
  --pristine=never
```

## 7. 完成标准

- 目标目录能独立调用脚本构建，不再引用 `/home/rogen/zephyrproject/Aliro_demo`。
- Aliro 核心及公共适配都位于组件，应用通过公开入口和产品回调使用，只有一个 main。
- 从空输出目录构建全部 sysbuild 域成功，后续无修改构建没有不必要重编译。
- 保留 NFC、MK8000 UART 460800、BLE 与 Matter 的现有配置；没有因拆库变更分区、持久化键号或擦除历史数据。
- 静态库版本、许可、SDK 依赖、补丁状态、产物路径、构建/烧录命令和上板验证结果均有记录。
- 纯 Aliro 配置只有在移除 Matter 后仍能编译、配置凭据并完成访问流程后，才标记为支持。

上述为初版方案；实施结果以以下记录为准。

## 8. 实施记录（2026-10-19）

- 原工程完整保留，目标应用已复制到 `examples/nrf54L15-DK/demo/demo_aliro/`。
- `component/thirdparty/aliro/` 保存 6 个原始静态库和配套头文件，二进制均与源文件逐字节一致。
- `component/aliro/` 已注册为独立 Zephyr module；公共服务放在 `runtime/`，原应用内的协议适配在 `integration/aliro/`，NFC 驱动在 `drivers/nfc/`。
- `opensdk_aliro` 为专用库目标，Matter 凭据桥接使用 `opensdk_aliro_matter` 目标，私有链接 chip 以取得 Matter 的头文件和编译定义；不依赖应用 target 的私有头文件搜索路径。
- Matter 的时间、访问文档和 delegate 实现归入 `backends/matter/`；默认时间行为不变，可注册自定义 UTC 时间来源。纯 Aliro 产品不在本轮验收范围内。
- 公开头文件为 `component/aliro/include/opensdk/aliro.h`，提供生命周期、状态、事件和可选时间源；原锁动作的 AccessManager 业务回调保持原方式。
- 已修正 CMake/Kconfig/CDDL 路径并让生成的 CBOR 对象链接到组件；原厂 `target_sources(app ...)` 的协议适配源码改由组件 target 构建。
- Zephyr sysbuild 根据目录名确定主镜像名，实际为 `demo_aliro`；所有后续 image 前缀参数应使用 `demo_aliro_...`。默认域仍包括 MCUboot、factory data 和主应用。
- `tools/build/environment.sh` 共享 SDK/工具链/venv 环境发现。Aliro 构建和烧录脚本保持独立，默认增量、支持 `-p always`、实时日志和烧录预览。
- 原基线主应用成功链接后，factory data 生成曾因工具链 Python 找不到 `libssl.so.1.1` 失败；补充工具链自带动态库搜索路径后，原工程完整 sysbuild 已通过。没有安装或替换系统依赖。
- 583 个导入文件的来源及原始哈希在组件 `upstream-files.sha256.json`；活动 NCS 依赖的冻结快照在 `ncs-manifest-frozen.yml`，原补丁只读检查在 `patches/status.json`。未修改共享 NCS。
- Makefile、LCD 脚本和 overlay 中上次重命名遗留的旧目录引用一并修复，使原有构建/测试入口继续有效。
- 原显示/UI/动画主机回归已通过；新增生命周期及时间后端主机测试已通过。

验证结果：

- 默认 debug 配置的完整 sysbuild 成功，并执行 `./build.sh -p always` 清理后全量复编成功；主应用、MCUboot 和 Matter factory data 均完成。
- 主应用 Flash **980976 字节**，RAM **252856 字节**；原基线分别为 980124 和 252856 字节，RAM 占用不变。MCUboot Flash 43256 字节、RAM 23680 字节。
- 随后 `make aliro` 无修改增量构建成功，没有重新编译 C/C++ 或链接固件。Matter GN 的生成/检查步骤仍由上游构建规则执行，内部 Ninja 显示无工作。
- `./download.sh --dry-run` 校验三个域的有效镜像成功：MCUboot HEX、factory data HEX、主应用 `zephyr.signed.hex`；签名和 `matter.ota` 均已生成。
- 从组件归档中确认导出 `sdk_aliro_*` 的 C ABI 符号；公开头文件通过 C11 语法检查。编译清单没有原 Aliro_demo 路径，也没有 watch main 或 MK8000 测试 main。
- 根 `make test` 通过：Aliro 生命周期/时间后端、显示驱动、LVGL UI、小球局部和全屏动画回归。

构建入口：`make aliro` / `make aliro PRISTINE=always`，或目标应用目录的 `./build.sh` / `./build.sh -p always`。
产物：`gccout/demo_aliro/v3.4.0/build/`；使用说明见 `examples/nrf54L15-DK/demo/demo_aliro/README.md`。
默认 debug 的 Matter + Aliro + MK8000 为本轮编译验收配置；未验证 release、其他板型、纯 Aliro 或 QM35。
未实际烧录或验证 NFC/BLE/UWB/Matter 运行行为，未提交 Git；原源码仓库和外部 NCS 源码未修改。

## 9. 完整第三方目录归位（2026-10-21）

- 此前按 Matter + Aliro 基线拆分，subsys 的 240 个文件均已迁入 runtime/后端，三个应用只迁入选定产品。用户现确认保留完整原工程结构。
- Aliro 全部集中到 component/thirdparty/aliro，补齐三个 applications、subsys、lib、docs、scripts、驱动示例和可选 Qorvo SDK；原 component/aliro 移除。核心二进制库恢复到 lib/aliro/bin。
- OpenSDK 生命周期、提取集成、Matter 后端与测试放在 opensdk；demo 仍保留独立 main、Matter 产品配置和构建烧录脚本。恢复 subsys 名称并同步 CMake/Kconfig/module、CBOR、UWB 脚本和测试路径。
- 本次输入快照 1483 个文件，不含嵌套 Git、构建输出或本地密钥输入；来源原工程和共享 NCS 均未修改。全部历史映射目标存在，三个应用和 subsys 文件齐全，6 个 Aliro 核心库与来源一致。
- 原始三套应用是源码保留，不等于全部已在新框架验收；本轮构建基线仍为 Matter + Aliro。新增完整快照清单和适配边界说明，保留历史迁移清单并修正目标路径。

本轮验证：默认 Matter + Aliro sysbuild 全部完成，主应用 Flash 980976 B、RAM 252856 B，MCUboot Flash 43256 B、RAM 23680 B，与目录整理前一致；完整性检查、生命周期/时间后端测试通过，构建清单无旧 component/aliro 路径。尚未烧录、未提交 Git。
