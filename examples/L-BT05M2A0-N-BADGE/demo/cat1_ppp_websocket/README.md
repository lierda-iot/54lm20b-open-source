# M20B CAT1 PPP 与 WebSocket demo

本示例在 BADGE 板上使用 M20B，通过串口 PPP 驱动 CAT1 模组联网，连接云端 WebSocket 服务并发送一条固定文本。

启动后，固件依次完成蜂窝电源使能、AT 检查、网络注册和拨号。收到 `CONNECT` 后，PPP 接管串口并取得 IPv4 地址。应用通过 DNS/TCP 建立 `ws://` 连接，发送 UTF-8 文本 `12345`（5 字节），随后关闭 WebSocket、TCP 和 PPP。

## 硬件与配置

BADGE 使用 UARTE21，M20B 的 TX 为 P1.26，RX 为 P1.25，默认 115200 baud、8N1、无流控。使用可联网的 SIM 并接好 LTE 主天线。蜂窝电源 EN 为 P0.04，高电平有效，默认使能后等待 2000 ms 再进入 AT 流程。

服务地址、发送内容、超时和可选 HTTP 头为构建期配置，默认值见 [Kconfig](Kconfig)。修改时可在 [prj.conf](prj.conf) 中覆盖以下选项。

| 配置项 | 用途 |
| --- | --- |
| `CONFIG_BADGE_WS_HOST`、`CONFIG_BADGE_WS_PORT`、`CONFIG_BADGE_WS_PATH` | 云端 WebSocket 地址 |
| `CONFIG_BADGE_WS_TEXT` | 要发送的 UTF-8 文本，默认 `12345` |
| `CONFIG_BADGE_WS_TIMEOUT_MS` | TCP 连接、WebSocket 握手及发送的超时，默认 10000 ms |
| `CONFIG_BADGE_WS_EXTRA_HEADER` | 可选 HTTP 请求头，默认留空 |
| `CONFIG_BADGE_MODEM_BAUDRATE`、`CONFIG_BADGE_MODEM_POWER_SETTLE_MS` | 主控串口速率与蜂窝电源稳定等待时间 |

## 构建与烧录

Windows 构建使用 NCS v3.4.0。脚本默认从 `C:/ncs/v3.4.0` 和 `C:/ncs/toolchains/dcbdc366a1` 加载 SDK 与工具链，可通过 `-NcsBase` 和 `-ToolchainBase` 指定安装目录。执行主机测试需要将 Clang 加入 `PATH`。

在本示例目录执行，将占位值替换为实际 J-Link 探针序列号。

```powershell
.\tests\run.ps1
.\build.ps1
.\flash.ps1 -SerialNumber '<J-Link 序列号>'
```

BADGE 固件输出到源码仓库根目录的 `gccout/badge_cat1_ws/zephyr/`，包含 `zephyr.hex` 和 `zephyr.elf`。烧录脚本执行全片擦除、编程、校验和复位。

参考 DK 可用 `.\build.ps1 -ReferenceDk` 单独构建，输出到 `gccout/badge_cat1_ws_dk`。该配置使用外部模组供电，UARTE00 的 TX 为 P2.08，RX 为 P2.07，运行速率为 3 Mbaud。

## 运行与验收

通过 SEGGER RTT 通道 0 查看日志。烧录进程退出后，可用 [capture_rtt.py](tests/capture_rtt.py) 的 `--reset` 参数启动采集并复位，RTT 地址从对应 `zephyr.elf` 的 `_SEGGER_RTT` 符号取得。

正常运行时，板端日志依次显示拨号进入数据模式、`PPP phase running`、`L4 connected`、IPv4 地址、`WebSocket握手成功`和`固定文本已完整发送`。完整验收以云端收到配置的文本为准。会话失败时，日志输出错误码，固件释放本次会话资源。
