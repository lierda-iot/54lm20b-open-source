# Matter + Aliro 门锁工程使用说明

本文以 Linux / Ubuntu（Bash）、nRF54L15 DK 为例，说明如何安装开发环境、编译和烧录 `applications/matter-aliro-door-lock-app`。

当前工程路径：`/home/rogen/zephyrproject/Aliro_demo/ncs-door-lock-and-access-control`。其他电脑请按实际位置替换命令中的路径。

## 1. 环境与硬件

| 项目 | 要求 |
| --- | --- |
| nRF Connect SDK（NCS） | **v3.4.0**，由本仓库 `west.yml` 指定 |
| Toolchain | 与 NCS v3.4.0 配套的 Nordic 工具链，含编译器、CMake、Ninja 和 Python 环境 |
| west | Zephyr / NCS 的工作区、编译和烧录工具；优先使用配套工具链中的版本 |
| 开发板 | 本文使用 nRF54L15 DK，板名为 `nrf54l15dk/nrf54l15/cpuapp` |
| 烧录工具 | SEGGER J-Link、nRF Util 的 `device` 命令及可用的 USB 调试连接 |
| 外设 | 当前配置使用外接 SPI NFC 读卡器、MK8000 UWB 模块及 DK 外部 Flash |

本工程包含本地修改：`prj.conf` 默认开启了 MK8000 UWB，不能直接按上游其他开发板示例套用。NFC 器件型号与初始化配置需与实际硬件一致，相关说明见 [NFC 使用说明](ai_doc/NFC_使用说明.md)。只接 DK 可以验证编译、烧录及部分 Matter 功能，完整 Aliro 解锁需要对应外设、凭据和兼容的控制端。

## 2. 安装 NCS 和工具链

推荐通过 **VS Code + nRF Connect for VS Code** 安装，在 SDK / Toolchain 管理界面选择 **v3.4.0**，同时安装 SDK 和配套工具链，再打开该版本的工具链终端。

也可以按 [Nordic 官方安装说明](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrf/installation/install_ncs.html)使用命令行。先下载安装 [nRF Util](https://www.nordicsemi.com/Products/Development-tools/nRF-Util)，放到 `PATH` 中，再执行：

```bash
nrfutil install sdk-manager
nrfutil sdk-manager install v3.4.0
nrfutil sdk-manager list
```

Linux 默认安装位置为 `~/ncs`。本机已有 SDK 位于 `/home/rogen/ncs/v3.4.0`，无需重复安装。请同时按官方说明安装 J-Link 和 Linux USB / udev 规则。

每次打开新的普通终端后，先进入 v3.4.0 工具链环境：

```bash
nrfutil sdk-manager toolchain launch --ncs-version v3.4.0 --shell
```

若使用 VS Code 提供的 v3.4.0 工具链终端，可直接进行下一步。

## 3. 安装或检查 west

在上述工具链终端中检查：

```bash
python3 --version
west --version
cmake --version
ninja --version
```

配套工具链通常已经包含 west。如果出现 `west: command not found`，或 `ModuleNotFoundError: No module named 'west'`，先确认已进入工具链环境；只把 `west` 可执行文件加入 `PATH` 并不够，还需要匹配的 Python 环境。

若使用自行管理的 Python 环境，可按 [west 官方安装说明](https://docs.zephyrproject.org/latest/develop/west/install.html)安装：

```bash
python3 -m venv "$HOME/.venvs/ncs-west"
source "$HOME/.venvs/ncs-west/bin/activate"
python3 -m pip install west
west --version
```

该步骤仅安装 west，不能替代 NCS、编译器及 NCS 所需的 Python 依赖。使用 Nordic 配套工具链时优先使用其内置环境，无需另建虚拟环境。

## 4. 确认 SDK 工作区

本文采用“已安装的 NCS SDK + 外部应用仓库”方式，后续命令在 **SDK 工作区**执行，应用源码和编译输出仍位于 `Aliro_demo`：

```text
/home/rogen/ncs/v3.4.0/
├── .west/
├── nrf/
├── zephyr/
├── modules/
└── bootloader/

/home/rogen/zephyrproject/Aliro_demo/
├── ncs-door-lock-and-access-control/
│   └── applications/matter-aliro-door-lock-app/
└── build/matter_aliro/
```

```bash
cd /home/rogen/ncs/v3.4.0
west topdir
west list zephyr nrf
git -C nrf describe --tags --exact-match
```

确认 SDK 根目录正确，且 `nrf` 对应 `v3.4.0`。如果 SDK 安装中断、依赖未下载完整，在此 SDK 工作区执行 `west update` 完成同步。已有本地 SDK 修改时先检查并保存修改，再更新。

不要在已有 `.west` 的 `Aliro_demo` 目录里重复执行 `west init`，也不要在该目录直接执行 `west update` 来代替安装独立 SDK，否则依赖会按该目录的 manifest 下载到另一套位置。

本仓库还携带 `zephyr/patches.yml`，涉及 NCS DFU、Matter BLE / ZAP 等适配。首次准备全新 SDK 时，在 SDK 根目录应用本配置相关补丁：

```bash
west patch \
  --patch-base /home/rogen/zephyrproject/Aliro_demo/ncs-door-lock-and-access-control/zephyr/patches \
  --patch-yml /home/rogen/zephyrproject/Aliro_demo/ncs-door-lock-and-access-control/zephyr/patches.yml \
  --dst-module nrf \
  --dst-module modules/lib/matter \
  apply
```

已适配过的 SDK 不要重复应用。补丁冲突或校验失败时先检查版本和已有修改。此命令只处理 NCS / Matter 补丁；当前 MK8000 配置不需要启用 Qorvo `vendor1` 依赖组。

## 5. 编译目标应用

在 **v3.4.0 工具链终端**执行：

```bash
cd /home/rogen/ncs/v3.4.0

west build --sysbuild \
  -b nrf54l15dk/nrf54l15/cpuapp \
  -s /home/rogen/zephyrproject/Aliro_demo/ncs-door-lock-and-access-control/applications/matter-aliro-door-lock-app \
  -d /home/rogen/zephyrproject/Aliro_demo/build/matter_aliro \
  --pristine
```

参数说明：

- `--sysbuild`：同时构建应用、MCUboot 和 Matter factory data；本工程需要使用此模式。
- `-b`：目标开发板。
- `-s`：目标应用源码目录。
- `-d`：构建输出目录。
- `--pristine`：清理该构建目录后重新配置，首次编译、切换板型或修改配置时使用。

应用的 `CMakeLists.txt` 已将本仓库加入 `ZEPHYR_EXTRA_MODULES`，正常情况下无需再传模块路径。

后续只修改源码时，可增量编译：

```bash
west build -d /home/rogen/zephyrproject/Aliro_demo/build/matter_aliro
```

主要产物位于：

```text
build/matter_aliro/
├── domains.yaml                         # 多镜像及烧录顺序
├── matter-aliro-door-lock-app/zephyr/    # 应用固件、.config、zephyr.dts
├── mcuboot/zephyr/                      # 引导程序
└── matter_factory_data/zephyr/          # 出厂数据、配网信息和二维码
```

## 6. 烧录与启动

通过 DK 的调试 USB 接口连接电脑并上电。若未安装 nRF Util 的设备管理命令，先执行：

```bash
nrfutil install device
nrfutil device list
```

在 SDK 工作区、同一工具链终端中烧录：

```bash
west flash -d /home/rogen/zephyrproject/Aliro_demo/build/matter_aliro
```

使用 sysbuild 根目录烧录，可按 `domains.yaml` 的顺序处理 MCUboot、factory data 和应用。首次烧录不能只下载应用固件，否则可能缺少引导程序或 Matter 出厂数据。

打开 DK 对应的串口，设置 **115200、8N1、无硬件流控**，复位开发板并查看日志。控制台使用 `uart20`；`uart22` 是 MK8000 通信接口，速率为 **460800**，不要混用。Shell 可用时输入：

```text
help
dl info
dl btaddr
```

当前默认启用了 Matter 配网自动广播。使用兼容的 Matter 控制端和 Thread Border Router 配网；二维码及手动配对码以本次构建生成的 `matter_factory_data/zephyr/factory_data.png` 和 `factory_data.txt` 为准。

Matter 配网完成后可验证上锁 / 解锁。Aliro 数字钥匙还需要兼容的控制端配置 Reader 参数和凭据，钱包卡片生成、NFC 和 UWB 解锁均取决于完整配置，不能仅通过 Matter 配网成功判断。

## 7. 当前 nRF54L15 外设接线

以下引脚取自 `applications/matter-aliro-door-lock-app/boards/nrf54l15dk_nrf54l15_cpuapp.overlay`：

| 接口 | DK 引脚 / 参数 |
| --- | --- |
| NFC SPI SCK / MOSI / MISO | P1.13 / P1.11 / P1.12 |
| NFC CS / IRQ | P2.08 / P0.04 |
| NFC 电源控制 | P2.06，高电平有效 |
| NFC SPI 速率 | 当前 8 MHz |
| MK8000 UART TX / RX | DK P1.02 → 模块 RX；DK P1.09 ← 模块 TX |
| MK8000 UART 参数 | 460800 baud |

外设与 DK 必须共地，供电与逻辑电平按模块硬件要求连接。DK 的内置 NFC 天线接口不能替代此处的外接 NFC 读卡器。

当前 overlay 删除了 `sw0`、`sw3` 和部分 LED，以避免引脚冲突。原有使用说明中的通用 Button 1～4 / LED1 映射不能直接作为本板接线依据；实际可用性以 overlay、生成的 `zephyr.dts` 和应用按键处理代码为准。默认启用了锁状态模拟，控制成功不代表已驱动物理门锁电机。

## 8. 常见问题

| 现象 | 检查方法 |
| --- | --- |
| 找不到 west / west 报 Python 模块错误 | 重新进入 NCS v3.4.0 工具链终端，检查 `west --version` |
| `west build` 不存在 | 在 `/home/rogen/ncs/v3.4.0` 执行，检查 SDK 的 Zephyr 依赖是否完整 |
| 找不到 Zephyr、编译器或 Python 包 | 确认 SDK 和工具链都已安装，且未混入系统 Python 或其他版本环境 |
| `Aliro library not found` | 检查 `lib/aliro/bin/` 静态库是否齐全，当前 Cortex-M33 BLE/UWB 配置需要对应的 `libaliro_ble.a` |
| 修改板型后配置冲突 | 使用 `--pristine` 重新编译；其他板型还需检查 MK8000、UART 和 overlay 配置 |
| Matter factory data 生成失败 | 确认使用 `--sysbuild`，并检查配套 Python 环境 |
| 找不到调试器或 USB 权限不足 | 检查调试 USB 接口、数据线、J-Link、`nrfutil device list` 及 Linux udev 规则；WSL 还需把设备转接到 Linux |
| NFC / UWB 初始化失败 | 核对模块供电、共地、SPI / UART 接线、波特率和 overlay；飞线较长时评估降低 SPI 速率 |
| Matter 成功配网但没有数字钥匙 | 检查控制端 Aliro 支持、Reader 配置和凭据下发 |

恢复出厂设置或全片擦除会清除配网信息和凭据，之后需要重新配网和配置数字钥匙。

进一步阅读：[应用运行说明](applications/matter-aliro-door-lock-app/USER_GUIDE.md)、[配网与解锁流程](applications/matter-aliro-door-lock-app/doc/commissioning_and_unlock_flow.md)。
