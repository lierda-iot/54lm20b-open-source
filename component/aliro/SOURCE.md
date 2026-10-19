# Aliro 组件来源与边界

迁移日期：2026-10-19。来源本机 `Aliro_demo/ncs-door-lock-and-access-control`，
分支 `linuxBranch`，提交 `8798ff8cb56329632dd5c49646e838f76167d95a`。
源代码仓库和原有构建输出保留不动。没有复制嵌套 Git、编辑器配置、密钥文件或发布镜像。

## 源码归属

| 当前位置 | 原位置 | 用途 |
| --- | --- | --- |
| `../thirdparty/aliro/` | `lib/aliro/` | 预编译核心、公开头文件与配置 |
| `runtime/` | `subsys/` | BLE、会话、存储、加密、工作队列、UWB 等 |
| `integration/aliro/` | `applications/matter-aliro-door-lock-app/src/aliro/` | 原应用内的公共协议适配 |
| `drivers/nfc/` | `drivers/nfc/` | ST RFAL 及 Zephyr PAL |
| `include/doorlock/` | `include/doorlock/` | 共享工具和服务声明 |
| `dts/`、`snippets/`、`cmake/` | 同名目录 | 绑定、可选配置、CBOR 生成规则 |
| `patches/` | `zephyr/patches/` | 仅保存原补丁，不自动应用 |
| `backends/matter/matter_access/` | `subsys/matter_access/` | Matter 凭据管理 |
| `backends/matter/time_utils_chip.cpp` | `subsys/aliro/time_utils/src/time_utils_chip.cpp` | Matter 时间后端 |
| `backends/matter/door_lock_delegate.cpp` | `subsys/aliro/door_lock_delegate/src/door_lock_delegate.cpp` | Matter Cluster 桥接 |
| `backends/matter/access_document_chip.cpp` | 应用 `src/aliro/storage/access_document_chip.cpp` | Matter 访问文档桥接 |

本轮修改：专用 `opensdk_aliro` 库目标、路径归位、模块注册、公共生命周期接口、可替换时间来源、
NFC 初始化/停止错误向上传递、凭据清理前停止传输；保留原协议实现、UCI 处理和持久化键号。
业务授权回调继续使用原 AccessManager API；新增事件接口是生命周期通知，不替代访问授权回调。
组件不能单独作为可执行程序，必须和匹配 NCS、Zephyr 配置及产品策略一起构建。
独立纯 Aliro 产品和跨版本二进制 SDK 尚未验收。

## 依赖

- NCS `v3.4.0`，nrf commit `99553055607b2e9885fbc80ccd11fa9da81c2df0`。
- Zephyr commit `bf801e4e3d19e1ffa76164346480cb7734dd2800`。
- Matter commit `1206d45da3271670e676f2371670a30154d4429e`。
- 本机工具链 `fbf7391cab`，C++17；保留原 CPU/ABI/功能配置。
- [ncs-manifest-frozen.yml](ncs-manifest-frozen.yml) 是外部 NCS 工作区的 `west manifest --freeze --active-only` 快照；
  被过滤的可选依赖没有下载，不列入这份活动依赖快照。manifest self 仍是 nrf，版本由上面的提交固定。
- 默认链接 `../thirdparty/aliro/bin/debug/cortex-m33/libaliro_ble.a`。
  release 选择由 `NCS_ALIRO_RELEASE` 决定，与原产品的 `DOOR_LOCK_RELEASE` 在 release 配置中同时设置。
- [upstream-files.sha256.json](upstream-files.sha256.json) 记录导入前各文件的校验值和源/目标映射；它不是修改后文件的完整性校验清单。
- [patches/status.json](patches/status.json) 记录对固定 SDK 的只读正向/反向 apply 检查。
  不匹配意味着需要审查，不代表所有修复都缺失或所有功能都已失效；本轮不修改共享 NCS。

许可沿用原 `LICENSE` 与各文件 SPDX。ST RFAL 和其他随附代码保留原许可。
预编译库不可视作可重编译协议源码；升级必须整体替换匹配的头文件、静态库和适配契约并重新验证。

## 复用方式

应用在 `find_package(Zephyr)` 前把本目录加入 `ZEPHYR_EXTRA_MODULES`，并配置 C++、Aliro 相关依赖。
module 负责注册本目录的 CMake、Kconfig、DTS 和 snippet 根。
原产品所需的 Kconfig 默认值、PSA 存储、线程栈及分区必须一起配置，不能只添加 `.a`。
应用保留自己的 main、Matter 数据模型与板级 overlay，不能同时引入 watch 的 kernel/core/main.c。
生命周期 API 声明在 [include/opensdk/aliro.h](include/opensdk/aliro.h)。
