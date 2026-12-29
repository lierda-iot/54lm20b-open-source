# M20B CAT1 PPP 与 WebSocket demo

**中文** · [English](README_EN.md)

本示例使用 BADGE 板的 M20B，通过串口 PPP 驱动 CAT1 模组，连接 `ws://` 服务并发送一条 UTF-8 文本，默认为 `12345`（5 字节）。每次启动最多执行一次。完整发送后关闭 WebSocket、TCP 和 PPP，交还串口并确认 AT 可用后保持 CAT1 供电，每 5 秒查询信号和蜂窝注册状态。不等待回显，不自动重拨或重发。示例使用明文 WebSocket，不提供 TLS 加密。

## 上电前准备

1. 在断电状态下装好可联网的 SIM，接好 LTE 主天线，使用带保护电路且能承受蜂窝发射峰值的单节电池。请勿仅依赖 USB 供电。
2. 核对模组支持 `AT+ECICCID`、`AT+CSQ` 和 `AT+CEREG?`。失败退出沿用 `AT+QPOWD=1` 与 `POWERED DOWN` 确认。M20B 持续运行，可随时接入 USB 查看本次日志。
3. 检查服务端地址、端口、路径和可选请求头。设备启动后会自动尝试连接配置的服务。

| BADGE 接口 | 配置 |
| --- | --- |
| CAT1 串口 | UARTE21，M20B TX=P1.26、RX=P1.25，默认 115200 baud、8N1、无流控 |
| 蜂窝电源 | P0.04，高电平有效，默认使能后等待 2000 ms 再初始化串口 |
| 电源管理 | nPM1300，I2C30，SCL=P0.06、SDA=P0.07，地址 `0x6B` |
| 诊断 | CON1 USB CDC 虚拟串口和 SEGGER RTT 通道 0 同时启用，UART21 专用于 AT 和 PPP |

## 服务与串口配置

服务地址、发送内容、超时和可选 HTTP 头为构建期配置，默认值见 [Kconfig](Kconfig)。修改时可在 [prj.conf](prj.conf) 中覆盖以下选项。

| 配置项 | 用途 |
| --- | --- |
| `CONFIG_BADGE_WS_HOST`、`CONFIG_BADGE_WS_PORT`、`CONFIG_BADGE_WS_PATH` | 云端 WebSocket 地址 |
| `CONFIG_BADGE_WS_TEXT` | 要发送的 UTF-8 文本，默认 `12345` |
| `CONFIG_BADGE_WS_TIMEOUT_MS` | TCP 连接、WebSocket 握手及发送的超时，默认 10000 ms |
| `CONFIG_NET_SOCKETS_DNS_TIMEOUT` | 域名解析总等待时间，本示例设置为 10000 ms |
| `CONFIG_NET_SOCKETS_DNS_BACKOFF_INTERVAL` | 首轮 DNS 等待 2000 ms。无响应时，Zephyr 在剩余时间内按指数退避重试，不重新拨号或重复发送业务文本 |
| `CONFIG_BADGE_WS_EXTRA_HEADER` | 可选 HTTP 请求头，默认留空 |
| `CONFIG_BADGE_MODEM_BAUDRATE`、`CONFIG_BADGE_MODEM_POWER_SETTLE_MS` | 主控串口速率与蜂窝电源稳定等待时间 |

## BADGE 电源保护

| 阶段 | 固件行为 |
| --- | --- |
| 启动 | 优先拉低 P0.04，延迟初始化 UART。异常复位时只做电源诊断，禁止本轮 CAT1 上电。EN 或 PMIC 不可用时终止业务并报告错误 |
| 自检 | 等待 2 秒后，在 5 秒内连续取得 5 组稳定读数，组间等待 100 ms。VBAT 3600～4250 mV，VSYS 3500～5350 mV，两者各自极差 ≤100 mV。任一路在窗口内从峰值下降超过 100 mV，或五组无回升、至少三次下降且累计下降 ≥50 mV，均拒绝上电 |
| 启动期间供电变化 | USB 在场位切换或同一窗口内任一路相对最低值上升超过 100 mV 时，保持 CAT1 断电，等 500 ms 后重新采集。切换当组不计入，受自检总时限约束 |
| USB 诊断 | 纯电池运行无需接 USB。USB 缺席、状态 `0x0C` 且 VBUS 低于 3600 mV 时无需精确为零。USB 在场、欠压位与低电压相符时报告 `USB_WEAK`，主电源正常可继续。VBUS ≥5500 mV 或在场且单独报过压时保护 |
| 温度与故障 | 达到停充门限或 110 °C、过热暂停、关键采样失效及严重充电错误立即拦截。单独的锁存充电超时（`ERR=0x20`）须同时复核当前电压、温度与 NTC 冷热状态，不自动清除故障 |
| 复测 | 启动期间完整样本出现温度或 USB 状态冲突时，最多复测 2 次并重新累计。运行中仅 USB 状态矛盾可快速复测 2 次，持续冲突触发保护。主电源越界不等待复测 |
| 上电与运行 | 自检及复位判定通过后最多使能一次 EN。先测 VSYS，再测 VBAT，目标周期 15 ms，约每 100 ms 做一次完整检查，每 5 秒报告。任一路低于 3400 mV 或超过对应上限、出现严重故障或进入信号监测前达到供电上限时，隔离 UART、拉低 EN 并终止业务，不重拨。M20B 继续运行并保留日志 |
| 进入监测前失败 | 在电源允许时释放 WebSocket、TCP、PPP，串口回到 AT 模式后申请模组关机。最多等待 65 秒，须收到 `POWERED DOWN`。仅收到 `OK` 时仍未确认关机。确认失败也会关闭 CAT1 供电，模组可能丢失未保存的数据 |

**主控保持运行**　正常结束、启动拦截和运行保护都不关闭主控电源，也不主动复位。上报后进入监测时主控继续调度，失败退出后保留心跳。保护只在 RAM 中记录，不读写 Flash 标记，无需为恢复业务清除历史标记。排除故障后正常冷启动会重新自检。蜂窝工作期间请勿复位或断电。

**复位与唤醒**　软件复位（`0x02`）和低功耗唤醒（`0x80`）均须通过完整电源自检。`debug` 仅供诊断。复位原因含看门狗、CPU 锁死等异常位或未知位时，本轮禁止给 CAT1 上电。每次复位均会重新判断。

**连续供电上限**　在 `prj.conf` 中设置 `CONFIG_BADGE_MODEM_MAX_ON_S` 并重新构建，单位为秒，默认 600，必须大于 0。日志中的 `max_on_s` 表示生效值。该时限覆盖搜网、收发、串口交接和失败关机，达到上限时报告 `CAT1_ON_TIMEOUT`，隔离 UART 并关闭 CAT1，M20B 继续运行。 成功进入信号监测后取消此时限，直到断电或故障保护。电压、温度和故障监测全程保留。持续驻网增加耗电。

保护窗口为工程初值。PMIC 采样无法直接反映主控 TP9 或模组 TP14 的瞬时波形，仍需硬件过流、短路与欠压保护。

## 构建与烧录

Windows 构建使用 NCS v3.4.0。脚本默认从 `C:/ncs/v3.4.0` 和 `C:/ncs/toolchains/dcbdc366a1` 加载 SDK 与工具链，可通过 `-NcsBase` 和 `-ToolchainBase` 指定安装目录。执行主机测试需要将 Clang 加入 `PATH`。

在本示例目录运行 `.\tests\run.ps1` 检查日志缓存、供电判断和单次会话。执行 `.\build.ps1` 构建 BADGE 统一固件，默认包含电源自检、USB 日志和 RTT。在 Programmer 中手动烧录源码仓库下的 **`gccout/badge_cat1_ws_usb/zephyr/zephyr.hex`**。保留同次构建的 `zephyr.elf` 供解析 RTT 地址。

也可将下方占位值替换为实际探针序列号，使用脚本烧录。**脚本会全片擦除，清除芯片上的程序和数据，随后编程、校验并复位。**

```powershell
.\flash.ps1 -SerialNumber '<J-Link 序列号>'
```

参考 DK 使用 `.\build.ps1 -ReferenceDk` 单独构建，输出到 `gccout/badge_cat1_ws_dk`。该配置使用外部模组供电，不执行 BADGE 的电源保护流程。UARTE00 的 TX 为 P2.08，RX 为 P2.07，运行速率为 3 Mbaud。

## 通过板载 Type-C 查看日志

1. 烧录 BADGE 固件。要观察纯电池启动，先按上电准备要求接好 SIM 和天线，断开调试器和 USB 后用电池冷启动。设备无需等待电脑即可自检和联网。
2. USB 接入会改变供电条件。可启动时接线，或在电池供电稳定时连接 CON1，保持主控运行。进入驻网监测后不会自动释放蜂窝供电。
3. 打开设备管理器中新出现的 COM 口，应用日志使用英文 ASCII。选择 UTF-8、115200、8N1、无流控，**置位 DTR**。波特率仅为终端设置。日志按设备启动时间排序，自动回放后继续实时输出。关闭再打开串口并重新置位 DTR 可再次回放，不触发重拨或重发。串口不接收控制命令。
4. 缓存仅保留本次启动的前 16 KiB 和其后最近 48 KiB。出现 `older data omitted` 表示中段已被覆盖。掉电或复位会清空缓存。若没有输出，先核对固件目录、数据线、COM 口及 DTR。

## 驻网信号日志

SIM 就绪后只查询一次 ICCID，完整编号仅写入日志，不加入固定上传文本。CON1 回放和 RTT 可见卡号，对外分享前须脱敏。日志中的同一时间戳再次出现可能是 USB 回放。

| 示例或关键字 | 含义 |
| --- | --- |
| `CAT1 ICCID=<卡号>` | 读取成功。错误时为 `CAT1 ICCID unavailable rc=...`，不会因此跳过正常的注册和拨号 |
| `CAT1 signal pre_dial` | 注册后、拨号前一次采样 |
| `Text sent, releasing PPP` | 本地完整发送，关闭数据连接。服务端收件仍需独立确认 |
| `CAT1 AT monitor active: interval_ms=5000 power_timeout=off protection=on` | 串口已回到 AT 模式。仅总时限解除，供电保护仍工作 |
| `CAT1 signal monitor CSQ=22 RSSI=-69dBm BER=0 csq_rc=0 CEREG=1 state=registered` | 示例值。立即采样，之后每 5 秒一次。CEREG 为 1 或 5 表示已注册，其他有效状态显示未注册。负数为查询错误码，状态未知 |

CSQ 取值 0 和 31 分别以 ≤−113 dBm 和 ≥−51 dBm 的边界显示，99 表示未知。查询异常时不沿用旧值，不以一次失网触发重新上报。参考 DK 仍使用原单次发送流程。

## 运行与验收

**2026-12-23 驻网监测版实板验收通过。** ICCID 完整打印一次，拨号前采样一次，用户确认云端收到固定消息。发送后出现 PPP 断开和 L4 断开日志符合预期。随后 AT 返回 OK，进入驻网监测。按设备时间统计，约 75 秒内采样 16 次，间隔约 5 秒，均为 `CSQ=31`、`RSSI>=-51dBm`、`CEREG=1`。跨 600 秒驻网、失网恢复和故障保护退出仍待实测。

**旧 DNS 版本的纯电池上报已通过实板验证。** 2026-12-22 实测中，PPP 联网后首次 DNS 查询用时 65 ms，WebSocket 握手成功，云端确认收到本次上报。CAT1 关机并释放供电后，M20B 继续输出心跳。65 ms 是该次测量值，弱网下的超时重试仍需实板验证。

也可在烧录工具释放探针后，通过 SEGGER RTT 通道 0 查看输出。使用 [capture_rtt.py](tests/capture_rtt.py) 时，用工具链 `arm-zephyr-eabi-nm` 从本次 `zephyr.elf` 读取 `_SEGGER_RTT` 地址，将下面两个占位值替换为实际值。按需用 `--dll` 指定本机 `JLink_x64.dll` 路径。

```powershell
python .\tests\capture_rtt.py --serial '<探针序列号>' --address '0x<RTT地址>' --seconds 240 --output .\startup-rtt.txt
```

上面的命令读取现有输出，不主动复位。只有确认蜂窝供电已关闭且需要重新启动时，才添加 `--reset`。

| 验收项 | 观察结果 |
| --- | --- |
| 启动与入网 | `Power check passed`、`CAT1 EN on`，随后 AT 有效应答，SIM 就绪并注册成功 |
| 域名解析 | `PPP DNS server` 显示当前 PPP 接口启用的 DNS 地址。`DNS resolved` 或 `DNS failed` 后的 `elapsed_ms` 是本次解析总耗时，包含内部重试。失败时保留解析错误码，随后关闭 PPP |
| PPP 与发送 | `PPP phase running`、`L4 connected`、IPv4 地址和 `WebSocket handshake OK`。发送后主动关闭 PPP，正常退出也会出现 `L4 disconnected` |
| 监测成功 | 主动释放数据连接后出现 `CAT1 AT monitor active`，无主动 QPOWD 或 EN 关断。检查 5 秒周期、失网恢复、跨 600 秒、云端只收一条 |
| 进入监测前失败 | 未触发保护且 AT 可用时按关机流程检查 `POWERED DOWN`、`EN off rc=0` 和 `module shutdown confirmed=1`。串口未交还时不抢占 |
| 保护 | `RESET_BLOCKED` 表示复位原因不允许启用 CAT1，`POWER_CHECK_FAILED` 表示自检失败，`POWER TRIP` 表示运行中触发保护。核对 `reason`、`rc` 及 EN 关断结果 |
| 云端收件 | 在服务端核对本次收到的文本与 `CONFIG_BADGE_WS_TEXT` 一致，默认应收到 `12345` |
| 主控持续运行 | 驻网监测、失败退出或拦截后输出 `M20B alive`，此后每 30 秒一次。核对 `uptime_s` 递增，`session_rc` 为会话返回值，`power_rc` 为运行监测首次故障码。启动即被拦截时只看 `power_rc=0` 不能判定自检通过 |

若启动被拦截，先查看复位原因和调试状态，再核对 VBAT、VSYS、VBUS、芯片温度、停充门限、DIE、CHG、ERR 及判定原因。会话失败时按日志中的首个错误定位。

`PPP DNS snapshot busy` 表示暂时无法读取服务器列表，`PPP DNS: no active IPv4 server` 表示当时未找到本接口启用的 IPv4 DNS。两种情况都会继续尝试解析。若出现 `DNS failed: -101`，结合耗时判断是否触及解析时限。随后出现的 `Session failed: -118` 是同次解析失败在会话层的返回值。
