# BADGE training data recorder for Windows

[中文](README.md) · **English**

Enable the built-in Bluetooth adapter in Windows and flash the [training firmware](../training/README_EN.md) to the BADGE. The Windows app runs without nRF Connect SDK. The firmware guide lists the SDK version needed to build the firmware. Open the `training_host` directory in PowerShell. On first use, create a Python 3.13 environment and install the dependencies.

~~~powershell
$hostEnv = Join-Path (Resolve-Path '..\..\..\..\..') 'gccout\badge_gesture_ble_host_env'
py -3.13 -m venv $hostEnv
$hostPython = Join-Path $hostEnv 'Scripts\python.exe'
& $hostPython -m pip install -r .\requirements.txt
& $hostPython .\app.py
~~~

1. Select a destination directory and choose the purpose of the session. Record training and validation data in separate sessions.
2. Click **Start test** (开始测试). The app scans for `BADGE-GESTURE-XXXX` and checks the acquisition service and board identity. If more than one device matches, select the target board.
3. Once valid samples arrive, click **Swipe left** (左滑), **Swipe right** (右滑), **Double shake** (双摇), **Still** (静止) or **Other movement** (其他动作) to begin labeling. Click the same button again to end the label. Each labeled segment must contain enough consecutive samples for a training window. Click **Stop** (停止) to save the recording.
4. Click **Export training CSV** (导出训练 CSV). The app creates an export folder in the selected directory and generates `train.csv`, `holdout.csv` and a segment index according to the recorded session purposes. The raw recordings retain short segments, labels interrupted by a disconnect and unlabeled samples.

Manually upload `train.csv` to Nordic Edge AI Lab. Set `class` to **Target** and `session_id` to **Session ID**. Use only the three acceleration columns for training. Reserve `holdout.csv` for independent validation.

[Nordic upload instructions](https://docs.nordicsemi.com/r/bundle/edge-ai-lab/page/model_creating_pipeline/data_uploading_and_setup.html/uploading-dataset) · [Training BLE protocol (Chinese)](../docs/training-ble-protocol.md)
