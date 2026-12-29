# BADGE 三轴手势识别应用固件

**中文** · [English](README_EN.md)

M20B 以 100 Hz 读取 DA228EC 三轴加速度，将 X、Y、Z 的有符号整数值（mg）送入 Neuton 98030 v20。模型每窗 128 点，步长 20 点。设备结合运动幅度、类别置信度和连续窗口判断左滑、右滑及双摇，每段动作最多通知一次。

## SDK 版本

目标构建组合为 **nRF Connect SDK v3.4.1** 和 **Nordic Edge AI Add-on v3.0.0**。该 Add-on 的 [west.yml](https://github.com/nrfconnect/sdk-edge-ai/blob/v3.0.0/west.yml) 将 `nrf` 固定在 `v3.4.1`。更换 SDK 版本前，请按 [Nordic 版本兼容规则](https://nrfconnectdocs.nordicsemi.com/addons/addon-edge-ai/latest/releases_and_maturity/release_model.html) 核对配套的 Add-on 和模型运行库。

## 构建与烧录

在 Windows PowerShell 中进入本目录。脚本默认使用 `C:\ncs\v3.4.1`、`C:\ncs\toolchains\4f5b6ad6dd` 和 `C:\ncs\sdk-edge-ai-3.0.0`。可用 `-NcsBase` 和 `-ToolchainBase` 指定 SDK 及工具链路径，构建时可用 `-EdgeAI` 指向含 `zephyr/module.yml` 的 Add-on 根目录。板级目标为 `nrf54lm20dk/nrf54lm20b/cpuapp`。

```powershell
.\build.ps1
.\flash.ps1 -SerialNumber <J-Link实际序列号>
```

构建输出位于源码仓库 `gccout/badge_gesture_application`。烧录将全片擦除，随后编程、校验和复位。[训练固件](../training/README.md) 与应用固件使用独立构建目录。

## 运行

按采集样本时的实际握持方向操作。[表盘](../README.md#表盘方向与蓝牙)仅作方向标记，旋转画面不会改变设备的 X、Y、Z 轴。广播和连接均配置为 +8 dBm。设备请求 15～30 ms 连接间隔、零外设延迟和 8 秒监督超时，实际参数由双方协商。断线后设备自动重新广播，展示端重连并订阅后先接收当前状态，随后显示新动作。

接通电源后，使用[展示上位机](../display_host/README.md)连接 `BADGE-APP-XXXX`，等待设备就绪。识别在板上完成，无需联网。BLE 仅发送[设备状态和识别事件](../docs/application-ble-protocol.md)。USB CDC 枚举成功且串口工具打开 DTR 后，可读取 `GESTURE`、`ERR` 及推理诊断记录。应用固件不输出逐点 XYZ，采集原始数据请使用训练固件。BLE 展示不依赖 USB。

v20 只有三个动作类别。设备使用运动门限及置信度过滤无效窗口，不能保证所有其他动作均被拒绝。连续无停顿的动作可能合并，轻微动作可能漏报。

手持测试中多次出现右滑被识别为左滑，详见[已知问题](../README.md#已知问题)。
