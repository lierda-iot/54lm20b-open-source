# M20B CAT1 PPP 与 WebSocket demo

本示例使用 BADGE 板的 M20B，通过串口 PPP 驱动 CAT1 模组，连接 `ws://` 服务并发送一条 UTF-8 文本，默认为 `12345`（5 字节）。每次启动最多执行一次。发送后主动关闭连接并释放蜂窝供电，不等待回显，不自动重拨或重发。示例使用明文 WebSocket，不提供 TLS 加密。

## 上电前准备

1. 在断电状态下装好可联网的 SIM，接好 LTE 主天线，使用带保护电路且能承受蜂窝发射峰值的单节电池。请勿仅依赖 USB 供电。
2. 核对模组支持 `AT+QPOWD=1` 并能返回 `POWERED DOWN`。模组关机未确认时，固件会保留上电锁。
3. 检查服务端地址、端口、路径和可选请求头。设备启动后会自动尝试连接配置的服务。

| BADGE 接口 | 配置 |
| --- | --- |
| CAT1 串口 | UARTE21，M20B TX=P1.26、RX=P1.25，默认 115200 baud、8N1、无流控 |
| 蜂窝电源 | P0.04，高电平有效，默认使能后等待 2000 ms 再初始化串口 |
| 电源管理 | nPM1300，I2C30，SCL=P0.06、SDA=P0.07，地址 `0x6B` |
| 诊断 | SEGGER RTT 通道 0，独立于 AT 和 PPP 串口 |

## 服务与串口配置

服务地址、发送内容、超时和可选 HTTP 头为构建期配置，默认值见 [Kconfig](Kconfig)。修改时可在 [prj.conf](prj.conf) 中覆盖以下选项。

| 配置项 | 用途 |
| --- | --- |
| `CONFIG_BADGE_WS_HOST`、`CONFIG_BADGE_WS_PORT`、`CONFIG_BADGE_WS_PATH` | 云端 WebSocket 地址 |
| `CONFIG_BADGE_WS_TEXT` | 要发送的 UTF-8 文本，默认 `12345` |
| `CONFIG_BADGE_WS_TIMEOUT_MS` | TCP 连接、WebSocket 握手及发送的超时，默认 10000 ms |
| `CONFIG_BADGE_WS_EXTRA_HEADER` | 可选 HTTP 请求头，默认留空 |
| `CONFIG_BADGE_MODEM_BAUDRATE`、`CONFIG_BADGE_MODEM_POWER_SETTLE_MS` | 主控串口速率与蜂窝电源稳定等待时间 |

## BADGE 电源保护

| 阶段 | 固件行为 |
| --- | --- |
| 启动 | 优先拉低 P0.04，延迟初始化 UART。异常复位、上电锁未清、保护区或 PMIC 不可用时保持蜂窝断电 |
| 自检 | 等待 2 秒，连续取得 5 组有效读数，组间等待 100 ms。VBAT 须在 3600～4250 mV，VSYS 须在 3500～5350 mV，两者各自极差均须 ≤100 mV |
| 输入与温度 | 核对 VBUS 实测值和输入状态。在场时须 ≥3600 mV 且 <5500 mV。芯片温度达到停充门限或 110 °C 即拦截。充电故障、过热暂停、采样失败或越界禁止上电 |
| 复测 | 只有完整样本中的温度或 VBUS 读数与状态标志冲突时，才在 EN 关闭的启动阶段最多复测 2 次。每次重新累计 5 组稳定读数，持续冲突则拒绝上电 |
| 上电与运行 | 写入并回读上电锁后使能 EN。独立线程每轮检查后等待 100 ms，约每 5 秒报告状态。VBAT 或 VSYS 低于 3400 mV、超过对应启动上限、出现供电异常、采样失败或上电达到 10 分钟时，立即隔离 UART、关闭 EN、保留锁并复位 |
| 关机 | 释放 WebSocket、TCP、PPP，串口回到 AT 模式后申请关机。最多等待 65 秒，须收到 `POWERED DOWN`。仅收到 `OK` 时仍未确认关机。确认失败也会关闭供电并留锁，模组可能丢失未保存的数据 |

**上电锁与恢复**　专用 RRAM 区从 `0x1FC000` 起，大小 4 KiB。只有模组确认关机、UART 隔离、EN 关断及供电复查均成功才清除标记。蜂窝工作期间请勿复位或断电。若提示上次未确认安全关机，请先检查电池、供电波形和模组关机应答。断电重启不会清除标记。排除故障并确认可丢失芯片全部数据后，才可全片擦除并重新烧录。

**调试复位**　软件复位（`0x00000002`）仅在启动时 `调试使能=1`、无其他故障且保护区为空时允许进入自检。该标志表示内核调试已启用，无法识别复位发起者。仅插入 USB 不保证放行。

保护窗口为工程初值。PMIC 采样无法直接反映主控 TP9 或模组 TP14 的瞬时波形，仍需硬件过流、短路与欠压保护。

## 构建与烧录

Windows 构建使用 NCS v3.4.0。脚本默认从 `C:/ncs/v3.4.0` 和 `C:/ncs/toolchains/dcbdc366a1` 加载 SDK 与工具链，可通过 `-NcsBase` 和 `-ToolchainBase` 指定安装目录。执行主机测试需要将 Clang 加入 `PATH`。

在本示例目录执行主机测试与构建。

```powershell
.\tests\run.ps1
.\build.ps1
```

BADGE 构建产物位于源码仓库根目录的 `gccout/badge_cat1_ws/zephyr/`。手动烧录时，在 Programmer 中选择该目录下的 `zephyr.hex`。保留同次构建的 `zephyr.elf` 供 RTT 地址解析使用。

也可将下方占位值替换为实际探针序列号，使用脚本烧录。**脚本会全片擦除，清除芯片上的程序、数据和上电锁，随后编程、校验并复位。**

```powershell
.\flash.ps1 -SerialNumber '<J-Link 序列号>'
```

参考 DK 使用 `.\build.ps1 -ReferenceDk` 单独构建，输出到 `gccout/badge_cat1_ws_dk`。该配置使用外部模组供电，不执行 BADGE 的电源保护流程。UARTE00 的 TX 为 P2.08，RX 为 P2.07，运行速率为 3 Mbaud。

## 运行与验收

烧录工具释放探针后，通过 SEGGER RTT 通道 0 查看输出。使用 [capture_rtt.py](tests/capture_rtt.py) 时，用工具链 `arm-zephyr-eabi-nm` 从本次 `zephyr.elf` 读取 `_SEGGER_RTT` 地址，将下面两个占位值替换为实际值。按需用 `--dll` 指定本机 `JLink_x64.dll` 路径。

```powershell
python .\tests\capture_rtt.py --serial '<探针序列号>' --address '0x<RTT地址>' --seconds 240 --output .\startup-rtt.txt
```

上面的命令读取现有输出，不主动复位。只有确认蜂窝供电已关闭且需要重新启动时，才添加 `--reset`。

| 验收项 | 观察结果 |
| --- | --- |
| 启动与入网 | `电源自检通过`、`蜂窝 EN 已使能`，随后 AT 有效应答，SIM 就绪并注册成功 |
| PPP 与发送 | `PPP phase running`、`L4 connected`、IPv4 地址和 `WebSocket握手成功`。发送后主动关闭 PPP，正常退出也会出现 `L4 disconnected` |
| 安全关机 | `POWERED DOWN`、`EN 关断 rc=0`、`模组关机确认=1`、`上电锁已解除`，最后输出 `固定文本已完整发送` |
| 云端收件 | 在服务端核对本次收到的文本与 `CONFIG_BADGE_WS_TEXT` 一致，默认应收到 `12345` |

若启动被拦截，先查看复位原因、调试使能和上电锁，再核对 VBAT、VSYS、VBUS、芯片温度、停充门限、DIE、CHG、ERR 及判定原因。会话失败时按日志中的首个错误定位。
