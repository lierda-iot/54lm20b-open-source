# OpenSDK 编译环境与依赖安装

更新日期：2026-12-09。本文面向 Linux x86_64 / Windows WSL2 + Ubuntu，说明需要安装的软件、版本、路径及首次配置顺序。例程功能见 [工程介绍](PROJECT_GUIDE.md)，提交要求见 [提交规范](../docs/COMMIT_CONVENTION_ZH.md)。

本文提供安装步骤，不会自动安装软件。SDK、工具链和 Python 环境安装在仓库外，不提交 Git；工程保留版本依据、依赖清单和补丁。

## 1. 需要安装哪些软件

| 软件或依赖 | 用途 | 是否需要 |
| --- | --- | --- |
| Ubuntu/Linux、Bash | 运行现有 .sh 构建脚本 | 需要；Windows 用户在 WSL2 内使用 Linux 环境 |
| Git | 获取工程、NCS 及 west 管理的仓库 | 需要 |
| GNU Make | 执行依赖 Make 的辅助构建步骤 | 使用相应工具时需要；具体构建入口见现有例程说明 |
| nRF Connect SDK 源码工作区 | nrf、Zephyr、nrfxlib、modules、bootloader 等 | 需要；SDK 不是只有 nrf 一个文件夹 |
| 匹配的 Nordic 工具链包 | ARM 编译器、CMake、Ninja、Python 和相关构建工具 | 需要；不使用宿主 gcc 替代 ARM 编译器 |
| Python 3.12 虚拟环境 | west、脚本和 Python 依赖 | 需要；现有脚本会检查 VENV_DIR/bin/activate |
| west | 管理 SDK 多仓库、构建及调用烧录 runner | 需要 |
| Python 依赖 | YAML、ELF、CBOR、加密、代码生成和数据处理 | 按固定 SDK 自带 requirements 安装/匹配 |
| 宿主 gcc/g++ | 编译宿主工具或执行例程保留的主机逻辑测试 | 按需安装，与 ARM 交叉编译器分开 |
| nrfutil 及 device 命令 | 默认 nrfutil runner 烧录和设备发现 | 烧录时需要；配套工具链可能已包含，无需重复安装旧版 Python nrfutil |
| SEGGER J-Link 软件 | J-Link 探针访问、烧录或调试 | 使用对应探针/runner 时需要，版本按 Nordic 配套要求选择 |
| Linux USB 权限规则 | 非 root 用户访问开发板/探针 | 连接硬件时配置 |
| usbipd-win | 把 Windows 上的 USB 探针透传给 WSL2 | 从 WSL 烧录/调试 USB 设备时需要，纯编译不需要 |
| VS Code、WSL 扩展、nRF Connect 扩展 | 编辑器、图形化 SDK 安装和调试 | 可选；命令行编译不依赖编辑器 |

上游安装方法参考 [Nordic SDK 安装](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/installation/install_ncs.html) 和 [Zephyr 环境指南](https://docs.zephyrproject.org/latest/develop/getting_started/index.html)。本工程的版本以接下来列出的固定基线为准，不随上游 latest 页面自动升级。

## 2. 固定 SDK 和工具链基线

`v3.4.0` 是脚本使用的版本标签及目录名；复现环境还必须核对实际 Git 提交，不能假设同名安装目录或公开 release tag 一定等价。

| 项目 | 基线 |
| --- | --- |
| NCS 目录/脚本版本 | `v3.4.0` |
| nrf 提交 | `99553055607b2e9885fbc80ccd11fa9da81c2df0` |
| Zephyr 提交 | `bf801e4e3d19e1ffa76164346480cb7734dd2800` |
| 工具链 bundle ID | `fbf7391cab` |
| Python | 配套工具链的 Python 3.12；现有脚本使用 python3.12/site-packages 路径 |
| west | `1.5.0` |

复现环境时核对上述真实提交、NCS 的 west manifest 及所选依赖组；版本目录名不能替代依赖快照。当前仓库不再保存历史工程的冻结清单，所需依赖以本工程基线和所用组件为准。

LVGL 和 libmad 已保存在 `component/thirdparty/`，由所选应用的 CMake/Kconfig 决定是否加入构建，避免再下载并链接重复副本。

## 3. 推荐安装布局与脚本查找顺序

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

现有脚本选择依赖的顺序：

1. 显式环境变量 `NCS_BASE`、`TOOLCHAIN_BASE`、`VENV_DIR` 优先。
2. 未指定 NCS_BASE 时，优先检查 `component/basePkg/ncs/$NCS_VERSION/nrf/west.yml`，不存在则使用 `$HOME/ncs/$NCS_VERSION`。
3. 未指定 TOOLCHAIN_BASE 时，优先检查 `tools/toolchain/$TOOLCHAIN_VERSION/opt/zephyr-sdk`，不存在则使用 `$HOME/ncs/toolchains/$TOOLCHAIN_VERSION`。
4. VENV_DIR 默认是仓库同级的 `.venv`，即 `open_sdk/../.venv`。

NCS_BASE 指向包含 nrf/zephyr 的工作区根，不是单独的 nrf 目录。TOOLCHAIN_BASE 指向完整工具链包根，不是其中 opt/zephyr-sdk。

推荐使用上述外部安装布局。若采用工程内完整安装，应使用脚本支持的路径，并继续由 `.gitignore` 排除安装内容。依赖目录的详细说明见 [NCS 安装布局](../component/basePkg/ncs/README.md)。

## 4. Ubuntu 宿主基础软件

下面命令供开发者在自己的环境首次安装时执行；已有依赖不需要因每次编译重新安装。

```bash
sudo apt update
sudo apt install --no-install-recommends \
  git make gcc g++ cmake ninja-build gperf ccache \
  device-tree-compiler wget xz-utils file unzip patch \
  python3-dev python3-venv pkg-config libssl-dev libffi-dev
```

SDK 构建应优先使用配套工具链中的 CMake/Ninja/ARM GCC。系统包主要用于启动、下载、宿主工具和组件测试，不能以“系统工具已安装”为由省略匹配的 Nordic 工具链。

Windows 用户在 WSL 内安装 Linux 版工具和 SDK，构建在 Linux 文件系统中进行，例如 `~/zephyrproject/open_sdk`。`\\wsl.localhost\Ubuntu\...` 是 Windows 访问路径，Bash 中使用 `/home/<用户>/...`。

## 5. 安装匹配工具链

可通过 nRF Connect for VS Code 的 Install SDK / Install Toolchain 功能安装，版本和安装位置按本工程基线选择。图形安装支持选择具体版本或 SDK 提交，操作见 [Nordic 安装说明](https://docs.nordicsemi.com/r/bundle/nrf-connect-vscode/page/get_started/quick_setup.html/installing-sdk-and-toolchain-for-the-first-time)。

使用命令行时，先按 [nRF Util 官方入口](https://www.nordicsemi.com/Products/Development-tools/nRF-Util) 安装适合 Linux x86_64 的 nrfutil，再使用 sdk-manager。示例：

```bash
nrfutil install sdk-manager
nrfutil sdk-manager toolchain install --toolchain-bundle-id fbf7391cab
```

这是选择工具链的命令，不会自动把 SDK 源码固定到上表提交。工具链公开索引是否提供该 bundle 由发行源决定；若查不到，使用维护者提供的匹配离线包，不把任意其他 bundle 当作等价替换。

安装工具及路径选项见 [sdk-manager 官方说明](https://docs.nordicsemi.com/r/bundle/nrfutil/page/nrfutil-sdk-manager/nrfutil-sdk-manager.html)。若安装路径不同，设置 TOOLCHAIN_BASE。应具有以下结构：

```text
toolchain-root/
├── opt/zephyr-sdk/sdk_version
├── usr/bin/
└── usr/local/
    ├── bin/python3.12
    └── lib/python3.12/site-packages/
```

仅安装独立 Zephyr SDK 不等于安装完整 Nordic 工具链包；现有脚本还会使用配套 Python 包和其他 host tools。

## 6. 创建 Python 环境并获取固定 NCS

以下以推荐目录为例，先替换为自己的实际位置：

```bash
export OPENSDK_ROOT="$HOME/zephyrproject/open_sdk"
export NCS_BASE="$HOME/ncs/v3.4.0"
export TOOLCHAIN_BASE="$HOME/ncs/toolchains/fbf7391cab"
export VENV_DIR="$HOME/zephyrproject/.venv"
```

使用配套 Python 创建虚拟环境；已有正确的虚拟环境可直接复用：

```bash
"$TOOLCHAIN_BASE/usr/local/bin/python3.12" -m venv "$VENV_DIR"
source "$VENV_DIR/bin/activate"
python -m pip install "west==1.5.0" PyYAML
```

对于**尚未初始化的新 SDK 路径**，可用 west 获取指定 nrf 提交及其 manifest 依赖：

```bash
west init -m https://github.com/nrfconnect/sdk-nrf \
  --mr 99553055607b2e9885fbc80ccd11fa9da81c2df0 "$NCS_BASE"
cd "$NCS_BASE"
west update
west zephyr-export
```

已有 SDK 工作区不要重复执行 init，不要覆盖正在使用的安装。可选择另一目录，或按维护者提供的固定版本安装包部署。不能只复制 nrf/ 或 zephyr/ 单个仓库；nrfxlib、bootloader、加密及其他所需模块应按该 NCS 版本的清单完整获取。

按该固定 SDK 自带清单安装 Python 依赖，避免手工只补几个报错包后留下版本不一致：

```bash
source "$VENV_DIR/bin/activate"
python -m pip install \
  -r "$NCS_BASE/zephyr/scripts/requirements.txt" \
  -r "$NCS_BASE/nrf/scripts/requirements.txt"
```

典型依赖包括 west、PyYAML、pyelftools、cbor2、cryptography、Jinja2 等，最终以固定 SDK 清单和配套工具链为准。现有脚本会接入工具链的 Python 包路径；不要使用 sudo pip 向系统 Python 混装依赖，也不要随意升级工具链内的包。

离线安装时准备匹配的工具链包、完整 west 工作区/项目镜像及所需 Python wheel；记录版本和校验值，保持离线包与本文固定提交一致。

## 7. 检查环境

在 OpenSDK 根目录执行：

```bash
source tools/build/environment.sh
python --version
west --version
cmake --version
ninja --version
git -C "$NCS_BASE/nrf" rev-parse HEAD
git -C "$NCS_BASE/zephyr" rev-parse HEAD
```

环境脚本会检查虚拟环境、nrf/west.yml、zephyr-env.sh 和 opt/zephyr-sdk/sdk_version。缺少时先修正安装或变量，不创建空文件绕过检查。

该脚本还会设置 `ZEPHYR_BASE`、`ZEPHYR_SDK_INSTALL_DIR`、`PATH`、Python 包路径和配套动态库路径，供后续构建工具使用。

可以检查 Python 模块解析：

```bash
python -c "import yaml, elftools, cbor2, cryptography; print('Python dependencies available')"
```

SDK/工具链路径不同的开发者，通过环境变量覆盖，不把个人绝对路径写入共享 CMake 或源码。

## 8. 构建与产物

本文维护 SDK 通用环境，不列出已经移除工程的编译入口。具体应用的目标板、编译参数、源码依赖和操作命令由 [examples/](../examples/) 下对应例程的说明维护。

当前保留的 LCD 例程见 [例程说明](../examples/L-BT05M2A0-N-BADGE/demo/lcd/doc/demo_lcd.md)。其脚本及默认界面依赖仍待迁移，现阶段应先完成 [构建依赖整理](../examples/L-BT05M2A0-N-BADGE/demo/lcd/doc/demo_lcd.md#当前构建限制)，再按例程说明编译。环境检查通过只说明环境依赖可访问，不能替代工程依赖和构建检查。

根目录 Makefile 的历史快捷入口尚未同步到当前目录结构，本说明不将它们作为可用构建命令。目录迁移后的源码、资源、头文件路径和公共 CMake 引用应一并核对。

本机构建产物放在 `gccout/` 下，具体子目录和日志位置由应用或脚本指定。普通单镜像 Zephyr 工程通常包含：

```text
gccout/<example>/<ncs-version>/<build-directory>/
├── CMakeCache.txt
└── zephyr/
    ├── zephyr.hex                 # 烧录镜像
    ├── zephyr.elf                 # 调试与链接分析
    ├── .config                    # 最终 Kconfig 配置
    └── zephyr.dts                 # 最终设备树
```

增量编译、干净构建及配置覆盖的参数以所用例程脚本为准。旧缓存和历史固件不能证明当前整理后的工程已通过构建。

只设置 `NCS_VERSION=<新版本>` 不构成 SDK 升级验收；还需要核对匹配工具链、头文件/API、板定义、依赖版本和已有平台适配。

## 9. 烧录与 WSL USB

纯编译无需连接开发板。需要烧录时，按所选 runner 准备匹配的 nrfutil/device、J-Link 软件及 Linux USB 权限规则。

烧录前先确认对应例程的脚本依赖已完整、当前配置已成功构建，并按例程说明检查镜像和目标设备。下载入口、试运行参数和探针选择由例程文档维护，不将旧工程的命令或镜像直接套用到当前工程。

使用 WSL2 时，还需在 Windows 安装 usbipd-win 并将对应 USB 探针附加到 WSL。Windows 侧安装工具与 WSL 内 Linux 版 J-Link/nrfutil 是两类依赖，不能混用可执行文件路径。操作见 [Microsoft WSL USB 指南](https://learn.microsoft.com/en-us/windows/wsl/connect-usb)。

nRF Util、device 命令、J-Link 和 Linux 规则的配套关系见 [Nordic 工具前置条件](https://docs.nordicsemi.com/r/bundle/nrf-connect-vscode/page/get_started/install.html/extension-prerequisites)。

## 10. 常见环境问题

| 现象 | 检查和处理 |
| --- | --- |
| Missing build dependency | 检查 NCS_BASE/TOOLCHAIN_BASE/VENV_DIR 的含义、路径及实际安装内容 |
| 找不到 west 或 Python 模块 | 使用匹配虚拟环境，按固定 SDK requirements 安装，确认脚本接入工具链包路径 |
| CMake 拒绝使用原构建目录 | 源码路径变更，选择新 BUILD_DIR 或执行一次 pristine，不手动修改缓存冒充另一个应用 |
| Kconfig 出现未知符号或找不到板型 | 检查真实 SDK 提交和目标板，不只看目录名 |
| west flash 段错误/环境混用 | 检查所用 Python、west、runner 和工具链是否来自匹配环境 |
| 编译成功但找不到探针 | 检查 USB 连接、WSL 透传、权限和 J-Link/nrfutil；这是硬件访问依赖 |
| 不确定依赖是否变化 | 比较真实提交、工具链 bundle 和所记录的依赖快照；在升级记录中说明变化 |

工程不自动下载或升级 NCS。建立新基线时记录版本、依赖快照、本地补丁及相应检查结果，按 [提交规范](../docs/COMMIT_CONVENTION_ZH.md) 提交工程内记录，安装目录继续独立管理。
