# BADGE gesture display app for Windows

[中文](README.md) · **English**

Enable Bluetooth in Windows and power on a BADGE running the [recognition firmware](../application/README_EN.md). Open the `display_host` directory in PowerShell. On first use, create a Python 3.13 environment and install the dependencies.

```powershell
$envDir = Join-Path (Resolve-Path '..\..\..\..\..') 'gccout\badge_gesture_display_env'
py -3.13 -m venv $envDir
$python = Join-Path $envDir 'Scripts\python.exe'
& $python -m pip install -r .\requirements.txt
& $python .\app.py
```

Click **Start test** (开始测试) to scan for 10 seconds. The app connects automatically if exactly one `BADGE-APP-XXXX` matches. If several match, select your board. While the app shows **Preparing** (准备中), keep the device still until the first full sample window is available. Start performing gestures when **Connected · Ready** (已连接 · 已就绪) appears.

- The board recognizes left swipes, right swipes and double shakes. The app displays the latest gesture, confidence and event sequence number from the device. After 1.5 seconds the display returns to **Waiting for gesture** (等待动作). The last 10 events remain visible below. You can continue performing gestures.
- Pause briefly after each gesture so the device can detect the end of the movement. If **Waiting for gesture** remains on screen, the app has received no new confirmed event.
- After a disconnect the app searches for the same device. To switch boards, stop the test and start again. If the board never appears, check Bluetooth, power, the installed firmware and whether another client is connected.
- Use `--start` to start a test automatically and `--log <file-path>` to log connections and notifications. Use the [training app](../training_host/README_EN.md) to record three-axis training samples.

[Application BLE protocol (Chinese)](../docs/application-ble-protocol.md)
