# BADGE 手势展示上位机

**中文** · [English](README_EN.md)

在 Windows 上开启蓝牙，给已烧录[识别应用](../application/README.md)的 BADGE 供电。进入 `display_host` 目录，首次运行时用 Python 3.13 创建环境并安装依赖。

```powershell
$envDir = Join-Path (Resolve-Path '..\..\..\..\..') 'gccout\badge_gesture_display_env'
py -3.13 -m venv $envDir
$python = Join-Path $envDir 'Scripts\python.exe'
& $python -m pip install -r .\requirements.txt
& $python .\app.py
```

点击「开始测试」后自动扫描 10 秒。唯一匹配的 `BADGE-APP-XXXX` 自动连接，多台时选择目标。显示「已连接 · 已就绪」后即可手持设备做动作。显示「准备中」时请先保持设备安静，等待首个完整窗口。

- 左滑、右滑和双摇由设备识别。界面显示最近动作、置信度和设备序号，1.5 秒后自动恢复「等待动作」。下方保留最近 10 条记录，可连续操作。
- 每次动作后短暂停稳，便于设备判断动作结束。界面停留在「等待动作」表示尚未收到新的确认事件。
- 断线后会自动寻找原设备。切换设备请先停止再开始。若一直找不到设备，请检查蓝牙、供电、固件类型和设备是否已被占用。
- 启动参数 `--start` 自动开始测试，可用 `--log 文件路径` 记录连接和通知。需要录制三轴训练数据时使用[训练上位机](../training_host/README.md)。

[应用 BLE 协议](../docs/application-ble-protocol.md)
