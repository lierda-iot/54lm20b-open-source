# Aliro 来源、完整目录与 OpenSDK 适配

更新日期：2026-10-21。来源为本机 `/home/rogen/zephyrproject/Aliro_demo/ncs-door-lock-and-access-control`。
参考 Git 分支 `linuxBranch`、提交 `8798ff8cb56329632dd5c49646e838f76167d95a`；此次同时保留来源目录中现有的 README 和应用使用指南改动，输入文件校验值见清单。
原工程和外部 NCS 未修改。`component/aliro` 已移除，Aliro 统一放在 `component/thirdparty/aliro`。

## 1. 当前结构

路径相对 `component/thirdparty/aliro/`：

```text
aliro/
├── applications/                 # 原工程全部三个应用源码
│   ├── aliro-access-control-app/
│   ├── matter-aliro-door-lock-app/
│   └── matter-door-lock-app/
├── subsys/                       # 原 subsys 恢复原名，含已验证的适配修改
├── lib/
│   ├── aliro/                    # 6 个预编译核心库、头文件及配置
│   └── qm35-aliro-sdk-main/       # 原工程附带的可选 Qorvo SDK
├── drivers/                      # NFC 驱动、PAL 及原驱动示例
├── include/doorlock/
├── cmake/、dts/、snippets/
├── zephyr/                       # module 注册及 SDK 补丁
├── scripts/                      # 证书/密钥生成工具，不含本地密钥输入
├── docs/、ai_doc/、tests/         # 原工程文档与测试
├── opensdk/                      # OpenSDK 新增适配，见下文
├── CMakeLists.txt、Kconfig
├── LICENSE、west.yml
└── README.md、README_zh-CN.md
```

此次导入源码和文档快照共 1483 个文件。包括三个 applications 的 115/170/70 个文件、subsys 的 240 个文件。没有导入嵌套 Git、编辑器配置、构建缓存、output 发布产物、`scripts/密钥.txt` 和已生成的 `compressed_cert.txt`。本地生成输入不属于协议核心源码。

这是厂商工程的完整源码目录归位，并非原封不动的镜像：保留之前已经验证的驱动、公共服务和构建适配；根 CMake/Kconfig 通过 opensdk 组合当前集成，Zephyr module 名为 opensdk-aliro。升级时需要审查本地修改。

## 2. 新增适配与原目录的关系

| 位置 | 职责 |
| --- | --- |
| `opensdk/src/sdk_aliro.cpp` | 公共生命周期、状态、事件、初始化和错误管理 |
| `opensdk/include/opensdk/aliro.h` | 应用调用的 C 接口 |
| `opensdk/integration/aliro/` | 从 Matter + Aliro 应用提取并适配的共享协议连接层 |
| `opensdk/backends/matter/` | Matter 凭据、时间和 Cluster 桥接 |
| `opensdk/CMakeLists.txt`、`Kconfig` | 组合核心库、subsys、NFC 和适配，按配置选择能力 |
| `opensdk/tests/` | 生命周期及时间后端电脑端验证 |
| `subsys/` | 原 runtime 恢复为 subsys；当前构建使用这里的服务源码 |
| `lib/aliro/` | 原 thirdparty/aliro 根目录中的 bin/include 恢复到原 lib/aliro 结构 |

为保留上游源码可读性，三个 applications 完整保留；其中选定产品的部分协议代码还存在于 opensdk/integration，带有迁移时的接口调整。当前构建只编译所选适配路径，不同时编译原 applications 内的 main 和集成副本。

原 subsys 中部分 Matter 实现仍保留原路径供来源对照，现行构建明确使用 opensdk/backends/matter 对应适配实现，避免重复链接。

## 3. Demo 单独调用

当前已验收的产品构建入口仍是 `examples/nrf54L15-DK/demo/demo_aliro/`。它保留产品 main、Matter 数据模型、板级 overlay 和 sysbuild 配置，在 find_package(Zephyr) 前将本 Aliro 根目录加入 ZEPHYR_EXTRA_MODULES。

调用链为：

```text
demo_aliro 的产品入口及策略
→ opensdk/include/opensdk/aliro.h
→ opensdk 适配 + subsys 服务 + NFC/平台后端
→ lib/aliro 的协议核心
→ NCS / Zephyr / BLE / PSA / UWB 等依赖
```

三个原始 applications 源码的存在不代表都已完成 OpenSDK 构建验收。它们不自动加入 demo；纯 Aliro、纯 Matter 产品需要各自适配和验证，不能同时链接多个 main。

默认核心库为 `lib/aliro/bin/debug/cortex-m33/libaliro_ble.a`。release 由 NCS_ALIRO_RELEASE 选择，与产品 release 配置保持一致。不能混用不同版本头文件、库或 CPU/ABI 配置。

当前依赖仍复用外部 NCS v3.4.0 和工具链 fbf7391cab：nrf `99553055607b2e9885fbc80ccd11fa9da81c2df0`，Zephyr `bf801e4e3d19e1ffa76164346480cb7734dd2800`，Matter `1206d45da3271670e676f2371670a30154d4429e`。不自动运行 west update 或应用 SDK 补丁。

## 4. 来源清单与验证

- [upstream-package.sha256.json](upstream-package.sha256.json)：本次完整输入快照、排除范围和目标路径；校验值对应适配前的来源文件。
- [upstream-files.sha256.json](upstream-files.sha256.json)：此前 583 条迁移来源映射，已同步目标路径，包含 demo 与提取代码；不是当前文件完整性清单。
- [ncs-manifest-frozen.yml](ncs-manifest-frozen.yml)：此前冻结的外部 SDK 活动依赖快照。
- [补丁检查记录](../zephyr/patches/status.json)：此前对固定 SDK 的 apply 检查结果；不代表自动应用或当前源码完整性证明。

当前 6 个核心 .a 与输入逐字节一致；源码、设备树、资源、配置和后端需要成套使用，不能把全部工程理解为一个不带依赖的 .a。

完整性检查：在 OpenSDK 根执行 `python3 component/thirdparty/aliro/opensdk/tests/check_source_layout.py`，检查导入文件、历史映射及核心库校验值。

组件验证命令：在 OpenSDK 根执行 `python3 component/thirdparty/aliro/opensdk/tests/run_host_test.py`。产品构建执行 `make aliro`，烧录继续使用 demo_aliro 的 download.sh。

许可沿用原 LICENSE 和各文件 SPDX；ST RFAL、Qorvo 及其他随附代码保留自身许可。最新构建结果见 demo 的 README；硬件功能仍需单独验收。

2026-10-21 验证：完整性检查、生命周期/时间后端电脑端验证通过；现有 demo_aliro 默认 sysbuild 编译链接完成（应用 980976B Flash / 252856B RAM，MCUboot 43256B Flash / 23680B RAM）。尚未实际烧录，另两套原始应用未单独验收。
