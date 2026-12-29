# BADGE 训练数据采集上位机

**中文** · [English](README_EN.md)

开启 Windows 内置蓝牙，并在 BADGE 上烧录[训练固件](../training/README.md)。上位机运行时无需安装 nRF Connect SDK。训练固件的 SDK 版本见上述固件说明。进入 `training_host` 目录，从 PowerShell 运行。首次使用时先创建 Python 3.13 环境并安装依赖。

~~~powershell
$hostEnv = Join-Path (Resolve-Path '..\..\..\..\..') 'gccout\badge_gesture_ble_host_env'
py -3.13 -m venv $hostEnv
$hostPython = Join-Path $hostEnv 'Scripts\python.exe'
& $hostPython -m pip install -r .\requirements.txt
& $hostPython .\app.py
~~~

1. 选择保存目录和会话用途。训练与验证分别录制。
2. 点击「开始测试」，上位机扫描 `BADGE-GESTURE-XXXX` 并核对采集服务和板卡标识。出现多个匹配设备时，选择目标板。
3. 收到有效样本后，点击「左滑」「右滑」「双摇」「静止」或「其他动作」开始标注，完成后再点同一个按钮结束标注。每个标注需包含足够的连续样本以形成训练窗口。点击「停止」保存录制。
4. 点击「导出训练 CSV」。上位机在所选目录新建导出文件夹，按已录制的会话用途生成 `train.csv`、`holdout.csv` 和分段索引。短片段、断连导致的未完成标注和未标注数据保存在原始记录中。

在 Nordic Edge AI Lab 手动上传 `train.csv`。将 `class` 设为 Target，`session_id` 设为 Session ID，只用三个加速度列训练。`holdout.csv` 用于独立验证。[Nordic 官方上传流程](https://docs.nordicsemi.com/r/bundle/edge-ai-lab/page/model_creating_pipeline/data_uploading_and_setup.html/uploading-dataset) · [训练采集 BLE 协议](../docs/training-ble-protocol.md)
