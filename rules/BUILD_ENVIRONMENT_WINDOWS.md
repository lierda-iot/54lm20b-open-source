# Lierda SDK Windows 原生开发环境安装指南

| 文档信息 | 内容 |
| --- | --- |
| 适用主控 | nRF54LM20B |
| 编写日期 | 2026-12-09 |
| 适用方式 | Windows 本机安装与编译，不依赖 WSL |
| 工程基线 | NCS `v3.4.0`；真实源码提交与 Windows 工具链需按第 7 节核对 |

## 1. 使用范围与安装路线

本文说明如何在 Windows 原生环境安装 Nordic 开发工具、NCS 源码和配套工具链，并完成基础编译验证。建议使用 Windows 11 x64；其他系统版本应先核对所选 NCS 与扩展的支持情况。[官方安装说明](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/installation/installing.html)

本说明参考《nRF-Connect-SDK 安装与入门》的工具准备、SDK 安装和环境检查思路，结合当前工程与 Nordic 官方命令重新整理。参考文章的可访问地址为 [博客园文章](https://www.cnblogs.com/jayant97/articles/17794804.html)，原链接末尾的 `.htmlx` 已按 `.html` 处理。

推荐顺序：安装 VS Code 与扩展 → 安装 Windows 版 NCS/工具链 → 打开工具链终端 → 核对版本与命令 → 编译 NCS 基础示例 → 按 OpenSDK 例程状态接入工程。

> 环境搭建与工程迁移分开验收。本指南中的 Windows 命令已根据文档和本地工具帮助核对，但未在 Windows 实机执行；当前 OpenSDK 例程仍有构建依赖待迁移，详见第 10 节。

### 1.1 与现有 WSL 文档的区别

| 项目 | Windows 原生环境 | Linux / WSL 环境 |
| --- | --- | --- |
| 源码路径 | `C:\work\open_sdk` 等 Windows 本地路径 | `/home/<user>/...` |
| NCS 示例位置 | `C:\ncs\v3.4.0` | `~/ncs/v3.4.0` |
| 工具链 | 下载 Windows x64 工具链 | 下载对应 Linux 工具链 |
| 终端 | VS Code 的 nRF Connect 终端，或已加载工具链的 PowerShell/CMD | Bash |
| 环境变量 | PowerShell 使用 `$env:变量名` | Bash 使用 `export` |
| 工具加载 | 使用扩展或 sdk-manager 启动工具链环境 | 当前 `tools/build/environment.sh` |
| USB 设备 | Windows 驱动与设备管理器 | WSL USB 透传及 Linux 权限配置 |

现有 [Linux / WSL 环境说明](BUILD_ENVIRONMENT.md)继续用于其对应平台。Windows 环境不直接复用 Linux 工具链二进制和 `bin/activate` 路径。

## 2. 需要准备的软件

| 软件 | 用途 | 安装说明 |
| --- | --- | --- |
| VS Code Windows x64 | 编辑、构建、烧录及调试界面 | 从 VS Code 官网安装 Windows 版本 |
| nRF Connect for VS Code | 管理 NCS、工具链与构建配置 | 在 VS Code 扩展市场搜索 Nordic 官方扩展并安装 |
| NCS 源码 | nrf、Zephyr、nrfxlib 等依赖 | 使用扩展或 sdk-manager 获取指定版本 |
| Nordic Windows 工具链 | Python、CMake、Ninja、交叉编译器及配套工具 | 使用与 NCS 对应的 Windows 包 |
| nRF Util | SDK/工具链管理、设备发现及烧录工具入口 | 命令行路线需要；使用当前原生 Windows 版本 |
| Git | 管理源码和 west 依赖 | 优先使用工具链环境中的 Git，也可安装 Git for Windows |
| SEGGER J-Link | 访问调试探针及 SWD 目标 | 烧录、调试前按 Nordic 扩展提示安装匹配版本 |
| 串口终端 | 查看 UART 或 CDC ACM 日志 | 按例程要求安装，可在开发环境完成后准备 |

NCS 工具链已经打包编译所需的主要工具，先使用其提供的 Python、CMake、Ninja 和编译器。独立安装的系统 Python 或 ARM GCC 不能仅凭名称相同就视为等价替代。

当前官方说明指出，NCS `v3.1.x` 及之后的工具链包包含 `nrfutil device`；独立 nRF Util 环境若未安装该命令，仍需单独添加。nRF Command Line Tools 的旧版安装流程不是本指南的必选步骤。[扩展依赖说明](https://docs.nordicsemi.com/r/bundle/nrf-connect-vscode/page/get_started/install.html/extension-prerequisites)

## 3. 推荐的目录布局

以下统一使用 C 盘短路径。也可以整体换到其他磁盘，初次搭建建议 SDK、源码与构建输出放在同一磁盘，减少跨盘路径问题。

```text
C:\ncs\
├── v3.4.0\
│   ├── .west\
│   ├── nrf\
│   ├── zephyr\
│   ├── nrfxlib\
│   ├── modules\
│   └── bootloader\
└── toolchains\
    └── <windows-toolchain-id>\

C:\work\
├── open_sdk\
│   ├── component\
│   ├── examples\
│   ├── rules\
│   └── tools\
└── build\
    └── ncs_hello_world\
```

- `<windows-toolchain-id>` 是安装器实际选择的工具链目录标识，需从安装结果或工具链列表记录。
- NCS 源码目录和工具链目录是两个不同位置；选择 SDK 时指向源码工作区，选择 Toolchain 时指向对应工具链。
- 工程现有 Linux 默认工具链标识 `fbf7391cab` 仅是已有环境记录，不能据此直接认定 Windows 下载包、目录及内容相同。
- 使用简短、无中文、无空格的路径。不要以 `\\wsl.localhost\...`、`/mnt/c/...` 或 Linux 路径作为 Windows 原生编译目录。

安装器默认布局和自定义目录规则见 [官方目录说明](https://docs.nordicsemi.com/r/bundle/nrfutil/page/nrfutil-sdk-manager/nrfutil-sdk-manager-install.html/default-installation-locations?contentId=G8RKfcS_LnTbYBVu2mmeXA)。

## 4. 安装 VS Code 和 Nordic 扩展

1. 从 [VS Code 下载页](https://code.visualstudio.com/download)安装 Windows x64 版本，按需启用资源管理器打开文件夹的入口。
2. 打开 VS Code，进入 Extensions，搜索 `nRF Connect for VS Code`，核对发布者为 Nordic Semiconductor 后安装。
3. 按扩展提示安装其依赖项；安装完成后重新打开 VS Code。
4. 点击侧栏 nRF Connect 图标，确认能看到 SDK/工具链管理入口。
5. 当前工作窗口应是本地 Windows 窗口，而不是左下角标有 `WSL: Ubuntu` 的远程窗口。

VS Code 是编辑器，Nordic 扩展是工程集成入口，NCS 是源码依赖，Toolchain 是编译工具集合；四者需要分别确认，安装扩展不代表 NCS 与工具链已经安装完成。

## 5. 安装 NCS 和配套工具链

### 5.1 推荐：通过 VS Code 安装

1. 在 nRF Connect 的 Welcome / Manage SDKs 界面选择 `Install SDK`。
2. 根据网络环境选择下载区域；中国大陆网络可选择 `Mainland China`。
3. SDK 类型选择完整的 `nRF Connect SDK`，与本工程的 Zephyr 架构对应。
4. 选择工程基线 `v3.4.0`。如果需要复现指定提交，先阅读第 7 节，再选择对应 revision。
5. 安装路径选择 `C:\ncs`。该路线会安装 SDK 及其匹配工具链。
6. 在 Output 面板选择 nRF Connect 日志，等待安装结束，再检查已安装的 SDK 与 Toolchain。

扩展按钮名称可能随版本调整，以上以功能为准。具体操作和下载区域设置见 [官方首次安装流程](https://docs.nordicsemi.com/r/bundle/nrf-connect-vscode/page/get_started/quick_setup.html/installing-sdk-and-toolchain-for-the-first-time)。只安装 `Install Toolchain` 时仍需另行准备完整 SDK 源码。

### 5.2 备选：通过 nRF Util 安装

从 [nRF Util 官方页面](https://www.nordicsemi.com/Products/Development-tools/nRF-Util)下载 Windows x64 原生工具，放到固定目录，例如 `C:\tools\nrfutil\nrfutil.exe`，将该目录加入用户 PATH，再新开 PowerShell。

以下命令在 Windows PowerShell 中执行；GUI 安装和此路线二选一即可，不必重复安装已有版本。

```powershell
nrfutil --version
nrfutil install sdk-manager
nrfutil sdk-manager config install-dir set "C:\ncs"
nrfutil sdk-manager search --region cn
nrfutil sdk-manager install v3.4.0 --region cn
nrfutil sdk-manager list
nrfutil sdk-manager toolchain list
```

预期是安装列表中能找到所需 SDK 及其工具链。`--region cn` 选择中国大陆下载源；其他区域可使用安装器默认源。如果版本未列出，先检查版本选择、下载区域和维护者提供的基线包，不用其他版本冒充同一基线。

安装参数见 [sdk-manager install](https://docs.nordicsemi.com/r/bundle/nrfutil/page/nrfutil-sdk-manager/nrfutil-sdk-manager-install.html/syntax?contentId=nOhzExaR~6uKnGbsr9ppkw)，自定义目录命令见 [安装路径配置](https://docs.nordicsemi.com/r/bundle/nrfutil/page/nrfutil-sdk-manager/nrfutil-sdk-manager-config.html/setting-and-unsetting-installation-directory?contentId=dL4N7D~rCCh9ugGFmMwAnA)。GUI 与命令行使用自定义路径时应选择同一个安装根目录。

## 6. 打开正确的工具链终端

优先在 VS Code 的 nRF Connect 工具链管理或终端入口中，选择刚安装的 SDK 和 Toolchain，再打开终端。若终端菜单提供 nRF Connect 配置，使用该配置，并确认命令解释器为 PowerShell 后再执行下面的 PowerShell 示例。

命令行也可显式在工具链环境中启动 Windows PowerShell：

```powershell
nrfutil sdk-manager toolchain launch --ncs-version v3.4.0 -- powershell.exe -NoExit -NoProfile
```

如果使用非默认安装目录且未设置全局安装目录，增加 `--install-dir "C:\ncs"`；若要锁定某个已确认的 Windows 工具链，使用 `--toolchain-bundle-id` 或 `--toolchain-path` 替代 `--ncs-version`，不要同时混用选择条件。

参考文章中的 `--terminal` 与当前安装版本的命令行可能不同，本指南使用显式启动命令。`--shell` 在官方当前语法中不支持 Windows，不能照搬 Linux 的启动方式。以本机 `nrfutil sdk-manager toolchain launch --help` 和 [官方启动语法](https://docs.nordicsemi.com/r/bundle/nrfutil/page/nrfutil-sdk-manager/nrfutil-sdk-manager-toolchain-launch.html/syntax?contentId=nkxBSZ_lpuMGTaJoBRfKOQ)为准。

在新终端中检查实际命令位置与版本：

```powershell
Get-Command git, python, cmake, ninja, west | Select-Object Name, Source
python --version
cmake --version
ninja --version
west --version
```

Python、CMake、Ninja 等应来自所选 Nordic 工具链环境。若命令解析到旧版 Anaconda、MSYS2、系统 ARM GCC 或其他 SDK，先重开正确的工具链终端，再检查；不要靠复制几个 exe 拼接环境。

## 7. 核对项目基线与精确源码

### 7.1 版本标识不等于实际源码提交

| 项目 | 当前 OpenSDK 记录 |
| --- | --- |
| NCS 目录/脚本标识 | `v3.4.0` |
| nrf 基线提交 | `99553055607b2e9885fbc80ccd11fa9da81c2df0` |
| Zephyr 基线提交 | `bf801e4e3d19e1ffa76164346480cb7734dd2800` |
| Windows 工具链 | 按所选 SDK/revision 安装 Windows 包，记录实际 bundle ID 与工具版本 |

这里的提交号来自本工程现有环境记录，不保证名为 `v3.4.0` 的公开安装包与其完全一致。安装完成后在工具链 PowerShell 中设置路径并核对：

```powershell
$env:NCS_BASE = "C:\ncs\v3.4.0"
$env:ZEPHYR_BASE = Join-Path $env:NCS_BASE "zephyr"
$env:OPENSDK_ROOT = "C:\work\open_sdk"
git -C "$env:NCS_BASE\nrf" rev-parse HEAD
git -C "$env:NCS_BASE\zephyr" rev-parse HEAD
Test-Path "$env:NCS_BASE\.west\config"
Test-Path "$env:NCS_BASE\nrf\west.yml"
Test-Path "$env:ZEPHYR_BASE\samples\hello_world\CMakeLists.txt"
```

如果路径检查失败，先修正路径或补齐工作区。提交不一致时区分“公共 NCS 安装验证”与“复现 OpenSDK 固定基线”，不要改文件夹名称来冒充版本一致。

### 7.2 可选：按指定 nrf 提交建立独立工作区

只有需要精确复现且维护者确认对应源码和工具链可用时，才执行本节。在第 6 节的工具链环境中，为新工作区选择一个尚未初始化的独立目录：

```powershell
west init -m https://github.com/nrfconnect/sdk-nrf --mr 99553055607b2e9885fbc80ccd11fa9da81c2df0 "C:\ncs\v3.4.0-opensdk"
Set-Location "C:\ncs\v3.4.0-opensdk"
west update
west zephyr-export
```

这一路线按 `nrf/west.yml` 拉取依赖，不能把复制单个 nrf/ 或 zephyr/ 仓库当作完整安装。已有 SDK 工作区不重复执行 `west init`。依赖下载失败时保留现场、修复网络后重新执行 `west update`，不批量删除已有 SDK。

完成后，将 `$env:NCS_BASE` 改为新工作区路径，重新设置 `$env:ZEPHYR_BASE`，并让 VS Code 构建配置选择该实际 SDK。工具链也要单独核对，不仅比较源码提交号。

Git 获取工作区与 CMake 注册机制见 [NCS 安装说明](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/installation/install_ncs.html)及本工程 [NCS 目录说明](../component/basePkg/ncs/README.md)。

## 8. 基础编译验证

### 8.1 先编译 NCS 自带示例

为排除 OpenSDK 当前目录迁移的影响，使用 NCS 自带 `hello_world` 做环境检查。在已选好工具链并设置第 7 节路径的 PowerShell 中执行：

```powershell
$sample = Join-Path $env:ZEPHYR_BASE "samples\hello_world"
$buildDir = "C:\work\build\ncs_hello_world"
west build -p always -b nrf54lm20dk/nrf54lm20b/cpuapp -d $buildDir $sample
Test-Path "$buildDir\zephyr\zephyr.elf"
Test-Path "$buildDir\zephyr\zephyr.hex"
```

本工程当前 NCS 板定义包含 `nrf54lm20dk/nrf54lm20b/cpuapp`。若新安装的版本找不到它，应核对真实 NCS 提交和安装范围，不直接换成其他芯片型号规避错误。

通过标准是：构建完成、返回成功、没有配置或链接错误，并生成该配置的 ELF/HEX。两项 `Test-Path` 应返回 `True`。纯编译不要求连接硬件，也不证明板上外设已验证。

### 8.2 通过 VS Code 配置构建

1. 在 nRF Connect 中使用添加现有应用的入口，选择 `hello_world` 示例目录。
2. 新建 Build Configuration，SDK 和 Toolchain 选择前面核对的安装。
3. Board 选择 `nrf54lm20dk/nrf54lm20b/cpuapp`，构建目录使用独立输出目录。
4. `hello_world` 先使用普通单镜像配置，再执行 Build。
5. 在 Output/终端中检查实际 `west build` 命令、所选 SDK 和构建结果。

具体 UI 名称随扩展版本变化，执行效果应与命令行验证一致。构建机制参考 [Zephyr 构建文档](https://docs.zephyrproject.org/latest/develop/west/build-flash-debug.html)。

## 9. 烧录工具和设备连接

环境检查通过后再准备硬件。安装匹配的 Windows J-Link 软件，连接具有相应供电和接口条件的目标设备，在 Windows 设备管理器及 nRF Connect Connected Devices 中确认识别结果。

需要独立 nrfutil device 命令时：

```powershell
nrfutil install device
nrfutil device list
```

官方设备命令说明见 [nrfutil 设备发现和烧录示例](https://docs.nordicsemi.com/r/bundle/nrfutil/page/nrfutil-ble-sniffer/wireshark_sniffer_requirements.html/programming-sniffer-firmware-using-nrfutil-device?contentId=UsseNMIPR8eKR72ARW3kZA)。

下面仅为实际 nRF54LM20 DK 和对应示例镜像准备的可选操作；自研板必须先具备其自己的设备树和供电配置，不能直接烧录 DK 镜像验证所有外设：

```powershell
west flash -d $buildDir -r nrfutil
```

多探针参数按 `west flash -d $buildDir -H -r nrfutil` 输出的 runner 帮助选择。Windows 本机直接访问其 USB 驱动，通常不需要 WSL 的 usbipd/udev 流程；此前附加给 WSL 的设备需先释放回 Windows。

应用日志的 USB/UART 端口、波特率、DTR 及 RTT 设置以对应例程为准。这里只验证开发环境和设备访问，不指定产品板引脚或电平。

## 10. 接入当前 OpenSDK 的注意事项

将源码放到 `C:\work\open_sdk` 等 Windows 本地目录，并在 VS Code 中打开所选应用目录；将构建配置的 SDK/Toolchain 设为已核对的 Windows 安装。

当前源码有两类独立事项需要完成：

| 事项 | 当前情况 | Windows 接入要求 |
| --- | --- | --- |
| 工具脚本 | `environment.sh` 使用 Bash、Linux 路径及 `.venv/bin/activate`；例程入口也是 `.sh` | 原生 PowerShell 不直接执行这些脚本，使用扩展或原生 west 流程；脚本移植另行实现 |
| 应用依赖 | 保留例程仍引用已删除的公共脚本、UI/资源路径；公共 CMake 引用也需随目录整理核对 | 先修复源码、资源和 CMake 依赖，再验证应用，安装工具链不能补回缺失源码 |

当前具体例程状态见 [LCD 例程构建限制](../examples/L-BT05M2A0-N-BADGE/demo/lcd/doc/demo_lcd.md#当前构建限制)。本指南不将已有根目录 Makefile 快捷入口视为已验证的 Windows 构建入口。

完成依赖整理后，在已加载工具链且设置好 `$env:ZEPHYR_BASE` 的终端，通过相应应用的 CMake/Kconfig/overlay 配置构建。不要复用 WSL 生成的 CMakeCache、Ninja 文件或旧构建目录；Windows 使用独立的 `gccout/` 子目录。

## 11. 安装完成后的验收记录

请按实际结果填写，不以本表预先认定已通过。

| 验收项 | 通过标准 | 结果 |
| --- | --- | --- |
| 本机窗口 | VS Code 使用本地 Windows 工作区 | 待填写 |
| SDK 安装 | 源码工作区完整，SDK 列表显示已安装 | 待填写 |
| 工具链 | Windows 包安装完成，已记录实际 bundle ID | 待填写 |
| 源码版本 | nrf、Zephyr 提交已记录并与目标基线比较 | 待填写 |
| 命令解析 | Python/CMake/Ninja/west 来自预期环境 | 待填写 |
| 基础编译 | hello_world 完成构建并生成 ELF/HEX | 待填写 |
| 设备访问 | 需要烧录时能够识别实际探针 | 待填写 |
| OpenSDK 应用 | 依赖迁移完成后单独构建、单独验证 | 待填写 |

建议保存 Windows 版本、VS Code/扩展版本、NCS 实际提交、工具链 bundle ID、Python/CMake/Ninja/west/J-Link 版本和构建日志。后续复现以这些记录为准。

## 12. 常见问题

| 现象 | 检查和处理 |
| --- | --- |
| 找不到 nrfutil | 核对 exe 所在目录是否加入用户 PATH，重新打开终端；也可先使用完整 exe 路径 |
| 找不到 west/CMake/Ninja | 当前终端未加载配套工具链，按第 6 节重新启动并检查 Get-Command |
| 版本可安装但无法下载 | 检查安装区域、网络及代理；GUI 可选 Mainland China，命令行可使用 --region cn |
| SDK 已有文件但找不到 .west | SDK 可能只复制了部分源码，检查安装结果或使用独立新目录初始化完整工作区 |
| 路径过长、出现中文或空格错误 | 使用 C:\ncs 和 C:\work 等短英文路径；必要时另行核对 Windows/Git 长路径设置 |
| 找不到 nRF54LM20B 板型 | 核对所选 SDK、真实提交、板定义和完整安装，不把其他板型视为同等替代 |
| 提示缺少 .sh、UI 源码或 CMake 文件 | 属于工程依赖整理问题，按例程文档修复，不反复重装 NCS |
| 找不到 /home、/mnt 或 bin/activate | 混用了 Linux/WSL 脚本，改用 Windows 原生路径和入口 |
| 找不到探针 | 检查线缆、设备供电、J-Link 驱动、设备管理器及 WSL 是否仍占用设备 |
| 编译成功但产品板不工作 | 确认实际硬件、overlay、电源和接口条件；编译成功不替代实板验证 |

## 13. 参考资料与文档维护

- [参考文章：nRF-Connect-SDK 安装与入门](https://www.cnblogs.com/jayant97/articles/17794804.html)
- [Nordic：安装 NCS](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/installation/installing.html)
- [Nordic：扩展依赖](https://docs.nordicsemi.com/r/bundle/nrf-connect-vscode/page/get_started/install.html/extension-prerequisites)
- [Nordic：首次安装 SDK 和工具链](https://docs.nordicsemi.com/r/bundle/nrf-connect-vscode/page/get_started/quick_setup.html/installing-sdk-and-toolchain-for-the-first-time)
- [Nordic：sdk-manager 命令](https://docs.nordicsemi.com/r/bundle/nrfutil/page/nrfutil-sdk-manager/nrfutil-sdk-manager.html)
- [Nordic：工具链启动语法](https://docs.nordicsemi.com/r/bundle/nrfutil/page/nrfutil-sdk-manager/nrfutil-sdk-manager-toolchain-launch.html/syntax?contentId=nkxBSZ_lpuMGTaJoBRfKOQ)
- [Zephyr：west 构建与烧录](https://docs.zephyrproject.org/latest/develop/west/build-flash-debug.html)
- [本工程 Linux / WSL 安装说明](BUILD_ENVIRONMENT.md)
- [本工程 NCS 目录说明](../component/basePkg/ncs/README.md)

官方在线文档会持续更新，项目依赖仍以维护者确认的基线和记录为准。更新本指南时同步更新 Word 导出版，避免两个版本的命令与基线不一致。
