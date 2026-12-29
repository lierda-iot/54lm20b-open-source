# BADGE 三轴加速度监测

**中文** · [English](README_EN.md)

M20B 每 100 ms 读取一组 DA228EC 三轴加速度。LCD 实时显示 X、Y、Z，板载 Type-C 虚拟串口上报同一组数据。两端均使用传感器坐标系和 mg 单位。

## 硬件

适用板卡为 L-BT05M2A0-N-BADGE V01。DA228EC 通过 I²C21 连接 M20B，7 位地址为 `0x27`，SDA 为 P1.02，SCL 为 P1.07。传感器量程为 ±2 g，内部采样率为 15.63 Hz，片内带宽约为 3.9 Hz。LCD 使用板载 GC9B72，CON1 提供 USB CDC ACM 虚拟串口。 [板级引脚说明](../../board_doc/LM20B_PERIPHERAL_PINOUT.md)

## 构建与烧录

Windows 构建使用 NCS v3.4.0 和 nRF Connect SDK 工具链 `dcbdc366a1`。连接 J-Link 后，在本目录执行以下命令，将占位值替换为实际探针序列号。烧录脚本执行全片擦除、编程、校验和复位。 [Windows 构建环境](../../../../rules/BUILD_ENVIRONMENT_WINDOWS.md)

```powershell
.\build.ps1
.\flash.ps1 -SerialNumber '<J-Link 序列号>'
```

默认固件为源码仓库下的 `gccout/badge_accel_monitor/zephyr/zephyr.hex`。两个脚本均支持用 `-NcsBase` 和 `-ToolchainBase` 指定安装路径。

## 运行与串口输出

1. 设备上电后自动进入 LCD 三轴页。设备保持供电时，LCD 可独立显示读数。
2. 用 USB 数据线将 CON1 接入电脑，打开枚举出的 CDC ACM 端口。串口终端可使用 115200、8N1、无流控，启用 DTR 后开始接收。
3. 稳态约每秒收到 10 行。每行以 CRLF 结束，数据字段为按 X、Y、Z 顺序排列的有符号整数，单位为 mg。

| 串口记录 | 含义 |
| --- | --- |
| `ACC,12,-34,998` | 一组有效样本，X 为 12 mg，Y 为 −34 mg，Z 为 998 mg |
| `ERR,INIT` | 传感器初始化失败 |
| `ERR,READ` | 传感器采样失败 |

等待有效数据或采样失败时，LCD 的数值显示为 `--`。采集恢复后，LCD 和串口恢复输出当前样本。启动和驱动诊断通过 RTT 输出。
