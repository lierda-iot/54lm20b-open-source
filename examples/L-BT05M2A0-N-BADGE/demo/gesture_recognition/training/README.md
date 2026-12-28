# BADGE 三轴训练数据采集固件

**中文** · [English](README_EN.md)

M20B 通过 I²C21 读取板载 DA228EC，每 10 ms 采集一组 X、Y、Z 加速度。传感器配置为 ±4 g 量程、125 Hz 内部采样率和约 31.25 Hz 片内带宽。可通过 BLE 在 Windows 上录制和标注，也可通过板载 CON1 的 USB 虚拟串口抓取原始数据。[训练上位机](../training_host/README.md)

## 持机与重连

按[固定表盘](../README.md#表盘方向与蓝牙)确认方向，采集时保持握姿一致。若训练与应用的表盘版本不同，以板体实际朝向为准。通过 `BADGE-GESTURE-XXXX` 采集时，广播和连接均使用 +8 dBm 配置。断线后设备自动重新广播。重新连接并开启新会话，再次标注中断的动作。前后两次录制的数据分别保存。

## 构建与烧录

训练固件使用 **nRF Connect SDK v3.4.0**，无需 Edge AI Add-on。Windows 构建脚本默认使用配套工具链 `dcbdc366a1`。进入 training 目录，从 PowerShell 构建。连接 J-Link 后，使用探针实际序列号烧录。烧录脚本执行全片擦除、编程、校验和复位。[Windows 构建环境](../../../../../rules/BUILD_ENVIRONMENT_WINDOWS.md)

~~~powershell
.\build.ps1
.\flash.ps1 -SerialNumber '<J-Link 序列号>'
~~~

默认镜像为源码仓库的 `gccout/badge_gesture_training/zephyr/zephyr.hex`。

## USB 采集与回放

用 USB 数据线连接 CON1，从 Windows 枚举结果查看端口。串口为 115200、8N1、无流控，打开 DTR 后开始发送。每行采用 ASCII 和 CRLF。数据示例 `DATA,100,1000,12,-34,998` 依次表示采样时隙序号、设备时间（ms）及 X/Y/Z（mg）。`ERR,INIT` 与 `ERR,READ` 分别表示初始化和读取失败。可用序号和设备时间检查缺样。

使用已安装 pyserial 的 Python。将示例中的 COM 口和输出目录替换为实际值。

~~~powershell
$captureDir = Join-Path (Resolve-Path '..\..\..\..\..\..') 'log\gesture-left-01'
python .\tools\record_capture.py --port COM4 --seconds 10 --label swipe_left --out $captureDir
~~~

脚本保存原始记录 `serial.txt`、含分段编号的 `samples.csv` 和采集统计 `summary.json`。可用 `--input <串口日志>` 代替 `--port` 回放已有文件。每次录制或回放使用新的输出目录。
