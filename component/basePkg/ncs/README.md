# nRF Connect SDK 依赖与安装目录说明

Lierda SDK 基于 [Nordic nRF Connect SDK（NCS）](https://www.nordicsemi.com/Products/Development-software/nRF-Connect-SDK) 开发，当前工程依赖 **NCS v3.4.0** 及匹配的 Nordic 工具链。

本文说明安装完成后的目录结构、各目录的用途，以及 Lierda SDK 应如何引用这些依赖。安装操作可参考 [Nordic 官方安装说明](https://docs.nordicsemi.com/r/bundle/nrf-connect-vscode/page/get_started/quick_setup.html/installing-sdk-and-toolchain-for-the-first-time)。

## 1. 推荐的安装布局

以下以 Linux / Windows WSL2 + Ubuntu 为例，`~` 表示当前 Linux 用户的主目录。

```text
~/ncs/
├── v3.4.0/                            # 完整的 NCS west 工作区
│   ├── .west/                         # west 工作区配置
│   ├── nrf/                           # Nordic SDK 主仓库及 west 清单
│   ├── zephyr/                        # Zephyr RTOS 与原生驱动
│   ├── nrfxlib/                       # Nordic 库与相关接口
│   ├── modules/                       # 清单管理的第三方依赖
│   └── bootloader/                    # MCUboot 等引导程序源码
└── toolchains/
    └── fbf7391cab/                     # 本工程当前使用的工具链包

~/zephyrproject/
├── .venv/                             # 项目使用的 Python 虚拟环境
└── open_sdk/                          # Lierda SDK 工程
    ├── component/
    ├── examples/
    ├── tools/
    └── README_ZH.md
```

NCS 源码、工具链和 Python 虚拟环境是三个独立部分。上述布局将它们与 Lierda SDK 源码分开，便于复用和升级；实际安装路径可以不同，通过环境变量指定即可。

NCS 工作区还可能包含其他目录，具体内容由该版本的 west manifest 和启用的依赖组决定。上图只列出本工程相关的主要目录。

## 2. 各部分应包含什么

### 2.1 NCS 源码工作区

`~/ncs/v3.4.0/` 应是一个完整的 west 工作区，主要目录用途如下：

| 路径 | 用途 |
| --- | --- |
| `.west/config` | west 工作区配置，记录 manifest 等信息 |
| `nrf/west.yml` | Nordic SDK 的 west manifest，描述依赖仓库及版本 |
| `zephyr/` | Zephyr 内核、原生驱动、设备树、构建和测试支持 |
| `nrfxlib/` | Nordic 库、协议栈相关组件及接口 |
| `modules/` | 按 manifest 获取的硬件抽象、加密及其他依赖模块 |
| `bootloader/` | MCUboot 等引导程序相关仓库 |

`NCS_BASE` 应指向同时包含 `nrf/`、`zephyr/` 等目录的工作区根，例如 `~/ncs/v3.4.0`。仅有 `nrf/` 或 `zephyr/` 一个仓库，不代表本工程所需的 NCS 依赖已安装完整。

### 2.2 Nordic 工具链

本工程当前使用的工具链 bundle ID 为 **`fbf7391cab`**。对应目录中应包含匹配的交叉编译器和构建工具，主要结构示例如下：

```text
~/ncs/toolchains/fbf7391cab/
├── opt/
│   └── zephyr-sdk/
│       └── sdk_version                # Zephyr SDK 版本标记
└── usr/
    ├── bin/                           # 工具链配套命令
    └── local/
        ├── bin/
        │   └── python3.12             # 配套 Python 入口
        └── lib/
            └── python3.12/
                └── site-packages/     # 配套 Python 包
```

上图只列出关键路径。`TOOLCHAIN_BASE` 应指向整个工具链包根目录 `~/ncs/toolchains/fbf7391cab`，由构建脚本继续定位其中的编译器及工具。

### 2.3 Python 虚拟环境

`~/zephyrproject/.venv/` 为本工程使用的 Python 虚拟环境，主要入口为：

```text
~/zephyrproject/.venv/
├── bin/
│   ├── activate                       # Bash 激活脚本
│   └── python                         # 虚拟环境 Python
└── lib/                               # 已安装的 Python 包
```

虚拟环境应使用匹配的 Python，并具备 west 及所用 NCS requirements 要求的依赖。目录存在只说明虚拟环境路径存在，不能替代依赖安装与版本检查。

## 3. 在 Lierda SDK 中指定路径

按上述布局安装后，可在 Bash 中设置：

```bash
export NCS_VERSION="v3.4.0"
export NCS_BASE="$HOME/ncs/v3.4.0"
export TOOLCHAIN_BASE="$HOME/ncs/toolchains/fbf7391cab"
export VENV_DIR="$HOME/zephyrproject/.venv"
```

| 变量 | 应指向的位置 |
| --- | --- |
| `NCS_VERSION` | 工程使用的 NCS 版本标识，当前为 `v3.4.0` |
| `NCS_BASE` | 完整 NCS 工作区根目录 |
| `TOOLCHAIN_BASE` | 完整 Nordic 工具链包根目录 |
| `VENV_DIR` | Python 虚拟环境根目录 |

现有构建脚本优先使用显式指定的路径。未指定时，会检查脚本支持的工程内安装位置，再查找 `$HOME/ncs/` 下的默认位置；虚拟环境默认位于 `open_sdk/../.venv`。

本目录 `component/basePkg/ncs/` 用于说明 NCS 依赖。现有 `toolchain/`、`v3.4.0/` 占位目录本身不包含完整安装内容；采用上面的外部布局时，无需将 NCS 或工具链复制到本目录。

## 4. 安装结果的基本核对

可先检查以下文件是否存在：

```text
$NCS_BASE/.west/config
$NCS_BASE/nrf/west.yml
$NCS_BASE/zephyr/zephyr-env.sh
$TOOLCHAIN_BASE/opt/zephyr-sdk/sdk_version
$VENV_DIR/bin/activate
$VENV_DIR/bin/python
```

再检查工具入口及实际源码版本：

```bash
"$VENV_DIR/bin/python" -m west --version
git -C "$NCS_BASE/nrf" rev-parse HEAD
git -C "$NCS_BASE/zephyr" rev-parse HEAD
```

目录名用于定位安装，实际源码提交、west manifest 和工具链版本才是复现构建的依据。应与本 SDK 的发布基线保持一致。完成路径核对后，可按 [SDK 中文说明](../../../README_ZH.md)选择例程构建。
