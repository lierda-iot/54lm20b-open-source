# MK8000 UWB 实现待办事项

## 当前状态

UCI 通信链路已打通，`uci_core_device_reset` 命令发出后收到 MK8000 响应（type=6, API_RET_NTF），
但 status=0xFF05 表示 reset 失败，原因是缺少硬件 Reset GPIO 序列。

## 阶段 1：硬件 Reset GPIO 序列

在 `_Init()` 中 `uh_worker_init()` 之前加入 MK8000 硬件复位：
- GPIO 拉低 200ms → 释放 → 等待 1s（参考 main.c 中的时序）
- 需要确认 Reset 引脚连接到 nRF54L15 的哪个 GPIO
- 在 overlay 中定义 GPIO 节点，代码中通过 DT 获取

## 阶段 2：解析 DeviceInfo，填充 mFwVersion

在 `uci_msg_callback` 中：
- 当 `whoami == UCI_GET_DEV_INFO && status == STATUS_OK` 时
- 从 `evt->pl.aret.param->dev_info` 提取版本信息
- 格式化写入 `mFwVersion[]`（如 "MK8000-UCI2.0-MAC1.3"）

## 阶段 3：实现 Ranging Session 配置

实现 `_ConfigureRangingSession()`：
- 调用 `uci_session_init()` 创建 session
- 调用 `uci_session_set_app_config()` 设置 Aliro 所需参数
  - URSK、Session ID、Protocol Version 等
- 在 callback 中处理 session init/config 的响应

## 阶段 4：实现 Ranging 启停

实现以下方法：
- `_InitiateRangingSession()` → `uci_range_start()`
- `_TerminateRangingSession()` → `uci_range_stop()`
- `_SuspendRangingSession()` → `uci_range_stop()` (或 session suspend)
- `_ResumeRangingSession()` → `uci_range_start()` (或 session resume)

## 阶段 5：处理 Ranging Data 上报

在 `uci_msg_callback` 中：
- 当 `evt->type == RANGE_DATA_NTF` 时
- 解析 `uci_range_data_ntf_t` 中的测距结果（距离、角度等）
- 通过 `mCallbacks` 上报给 Aliro 框架，触发门锁开关决策
