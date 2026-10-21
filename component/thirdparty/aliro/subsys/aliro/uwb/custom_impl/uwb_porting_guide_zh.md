# 第三方 UWB 芯片移植指南（基于 UCI Host v4.0.0_r2）

适用范围：

* `subsys/aliro/uwb/custom_impl`
* `D:\Aliro_demo\uci_host_v4.0.0_r2\src`

本文面向当前这条移植路线：

* Aliro 上层框架保持不动
* 参考 `qm35_impl` 的接口行为
* 新芯片通过 UCI Host SDK 接入
* `HandleBleMessage()` 现阶段只做日志观察，不参与 Aliro BLE 消息处理

## 1. 移植目标

第一阶段先只实现最小可运行链路：

* UWB 设备初始化
* Aliro ranging session 配置
* session 启动 / 停止 / 销毁
* 距离数据上报到 `mRangingData`
* 会话状态上报到 `mRangingSessionStateChanged`

这阶段先不做：

* Aliro BLE 载荷桥接
* radar
* front/back disambiguation
* 完整 suspend/resume 语义

## 2. 现有接口职责

`custom_impl` 里需要实现的核心接口如下：

| 接口 | 作用 | 当前建议 |
|---|---|---|
| `_Init()` | 初始化 UWB 子系统，保存回调，准备设备 | 必须实现 |
| `_Deinit()` | 释放 UWB 资源 | 必须实现 |
| `_BleTimeSync()` | BLE 与 UWB 的时间同步触发 | 可先空实现 |
| `_HandleBleMessage()` | 处理上层送下来的 Aliro BLE UWB 消息 | 当前只做日志，返回成功 |
| `_ConfigureRangingSession()` | 用 sessionId、URSK、协议版本配置会话 | 必须实现 |
| `_InitiateRangingSession()` | 启动会话 | 必须实现 |
| `_TerminateRangingSession()` | 停止并销毁会话 | 必须实现 |
| `_SuspendRangingSession()` | 挂起会话 | 可先用 stop 近似 |
| `_ResumeRangingSession()` | 恢复会话 | 可先用 start 近似 |
| `_GetFirmwareVersion()` | 返回固件版本 | 建议实现 |
| `_IsInitialized()` | 返回初始化状态 | 必须实现 |
| `_StopRadarSession()` | 停止雷达会话 | 保持空实现即可 |

## 3. 应用层对 UWB 的实际要求

当前应用侧真正依赖的点很明确：

1. `AccessManager` 会在创建测距会话时调用 `ConfigureRangingSession()`
2. 会在会话结束时调用 `TerminateRangingSession()`
3. 会从 `mRangingData` 中提取距离
4. 距离格式必须是 **2 字节大端、单位厘米**

也就是说，只要你先把以下链路跑通，主流程就能进入“能出距离”的状态：

* `Init`
* `ConfigureRangingSession`
* `InitiateRangingSession`
* `TerminateRangingSession`
* `mRangingData`

## 4. UCI Host SDK 可直接利用的能力

从 `uci_host_v4.0.0_r2` 看，以下能力已经具备：

* 创建设备实例：`uh_create_uwbs()`
* 查询设备信息：`uh_core_get_dev_info()`
* 查询能力：`uh_core_get_caps_info()`
* Aliro session 初始化：`uh_sess_aliro_init()`
* session 启动：`uh_sess_start()`
* session 停止：`uh_sess_stop()`
* session 销毁：`uh_sess_deinit()`
* 会话测距结果通知：`UCI_SESSION_INFO_NTF`
* Aliro controlee 距离字段：`uci_meas_t.aliro_cntrlee.dist`

因此，**基础测距移植是可行的**。

## 5. `custom_impl` 到 UCI SDK 的映射建议

| `custom_impl` 接口 | UCI SDK 候选接口 | 说明 |
|---|---|---|
| `_Init()` | `uh_create_uwbs()`、`uh_core_get_dev_info()`、`uh_core_get_caps_info()`、`uh_assign_reasm_buf()` | 创建 UCI 实例，查询信息和能力 |
| `_Deinit()` | `uh_sess_stop()`、`uh_sess_deinit()` | 清理所有活动会话 |
| `_BleTimeSync()` | 平台自定义 | 当前可空实现 |
| `_HandleBleMessage()` | 无 | 当前只打印日志即可 |
| `_ConfigureRangingSession()` | `uh_set_aliro_params_to_def()`、`uh_sess_aliro_init()` | 配置 Aliro session 参数 |
| `_InitiateRangingSession()` | `uh_sess_start()` | 启动测距 |
| `_TerminateRangingSession()` | `uh_sess_stop()`、`uh_sess_deinit()` | 结束会话 |
| `_SuspendRangingSession()` | `uh_sess_stop()` | 没有真 suspend 时先这样做 |
| `_ResumeRangingSession()` | `uh_sess_start()` | 没有真 resume 时先这样做 |
| `_GetFirmwareVersion()` | `dev_info` 回包 | 提取固件版本 |
| `_IsInitialized()` | 本地状态位 | 查询完成后置位 |

## 6. 必须补齐的平台移植层

UCI Host 是异步架构，不是简单的同步 API 封装。  
你必须先实现 `plat_template/uh_port.h` 里这批接口：

* `uh_sched_me()`
* `uh_intf_open()`
* `uh_intf_close()`
* `uh_send()`
* `uh_buf_release()`
* `uh_malloc()`
* `uh_free()`
* `uh_enter_critical()`
* `uh_exit_critical()`
* `uh_recov_from_timeout()`
* `uh_get_tick()`

同时平台侧还必须正确调用：

* `uh_plat_submit_pkt()`
* `uh_plat_send_cmplt()`
* `uh_easy_loop()`

建议做法：

1. UWB 总线驱动收到芯片上报的 UCI 数据后，调用 `uh_plat_submit_pkt()`
2. 底层总线发送完成后，调用 `uh_plat_send_cmplt()`
3. 建一个 worker 线程或事件任务持续驱动 `uh_easy_loop()`

## 7. 会话管理建议

这里有一个非常关键的点：

Aliro 的 `SessionContextHandle` 和 UCI 的 session handle **不是同一个东西**。

建议在实现里维护两层映射：

* `Aliro ConnectionHandle` -> 本地 session context
* 本地 session context -> UCI session handle

推荐 session context 至少包含这些字段：

* `Aliro::ConnectionHandle`
* `Aliro sessionId`
* `uint32_t uciSessionHandle`
* `bool sessionHandleValid`
* 当前 `RangingSessionState`

原因：

* `uh_sess_aliro_init()` 是异步的
* 真正的 `uciSessionHandle` 要等 `UCI_SESSION_INIT_RSP` 返回后才能拿到
* 后续 `start / stop / deinit` 都要用这个 handle

## 8. Aliro 参数配置建议

调用 `uh_sess_aliro_init()` 前，先填 `uh_aliro_params_t`。

重点字段建议优先关注：

* `dev_type`
* `priority`
* `no_of_cntrlee`
* `sts_idx`
* `sess_key`
* `rng_proto_ver`
* `mac_mode`
* `channel`
* `ci`
* `sess_info_ntf`

其中：

* `sess_key` 可直接使用上层传入的 URSK
* `rng_proto_ver` 对应 Aliro 协议版本
* `mac_mode` 需要结合芯片能力位确认

另外要注意一个 SDK 可疑点：

`easy_intf.c` 里 `uh_sess_aliro_init()` 对 `final_data2_flag` 的打包，看起来像把 `params->sts_idx` 传了进去，而不是 `params->final_data2_flag`。  
这个地方建议你在正式联调前，和芯片厂 SDK 版本说明核一下。

## 9. 状态回调映射建议

收到 `UCI_SESSION_STATUS_NTF` 后，建议按下面方式映射到 Aliro 的 `RangingSessionState`：

* `INIT` -> `Initialized`
* `IDLE` -> `Idle`
* `ACTIVE` 且前态为 `Idle` -> `Ranging`
* `IDLE` 且前态为 `Ranging` -> `RangingSuspended`
* `ACTIVE` 且前态为 `RangingSuspended` -> `RangingResumed`
* `DEINIT` -> `Destroyed`

这样可以基本保持和 `qm35_impl` 的行为一致。

## 10. 距离上报实现要求

距离上报的关键点只有一个：  
**给应用层的格式必须保持 2 字节大端。**

实现建议：

1. 在 `UCI_SESSION_INFO_NTF` 中判断 `meas_type == UCI_MEAS_ALIRO_CNTRLEE`
2. 从 `meas->aliro_cntrlee.dist` 取距离值
3. 转成 2 字节大端
4. 通过 `mRangingData` 回调给上层

注意：

* 距离单位是厘米
* 如果芯片返回非法值，比如 `0xFFFF`，建议直接丢弃或打印日志
* 如果你想保持和 QM35 一样的策略，也可以把超过一定阈值的距离过滤掉

## 11. `HandleBleMessage()` 当前阶段的处理策略

按你当前的约束，这个接口先不要作为阻塞项。

建议实现为：

* 记录日志
* 打印长度、会话句柄、前几个字节
* 返回 `0`

也就是说，这一阶段它只是“观察 Aliro 协议给出来的数据”，不做真实解析、不做下发、不做回应。

## 12. 推荐的最小实现顺序

建议按下面顺序落：

1. 先实现 UCI 平台层
2. 实现 `_Init()` / `_Deinit()` / `_IsInitialized()`
3. 实现 `_ConfigureRangingSession()`
4. 实现 `_InitiateRangingSession()`
5. 实现 `_TerminateRangingSession()`
6. 实现 `UCI_SESSION_INFO_NTF` 到 `mRangingData` 的转换
7. 实现 `UCI_SESSION_STATUS_NTF` 到 `mRangingSessionStateChanged` 的转换
8. 最后补 `_HandleBleMessage()` 的日志占位

## 13. 验收清单

最小版本建议至少验证以下项目：

* `Init()` 成功，`IsInitialized()` 返回 true
* 能拿到设备信息和能力信息
* `ConfigureRangingSession()` 能成功创建会话
* 能从异步回调拿到 UCI session handle
* `InitiateRangingSession()` 后能收到 `UCI_SESSION_INFO_NTF`
* 能把距离正确转换成 2 字节大端
* `TerminateRangingSession()` 后资源能正常释放
* `HandleBleMessage()` 被调用时只打印日志，不影响主流程

## 14. 最终建议

这次移植建议明确分两阶段：

### 阶段 1

目标：先跑通基础测距

实现范围：

* 初始化
* Aliro session 配置
* 启动 / 停止 / 销毁
* 距离回调
* 状态回调

### 阶段 2

目标：补完整协议能力

实现范围：

* `HandleBleMessage()` 真正接入 Aliro BLE 载荷
* `mBleMessageTransmit` 反向消息链路
* 真正的 suspend / resume
* radar / front-back / diagnostics 等扩展能力

如果现在目标只是“先把 UWB 距离测出来并接到 Aliro AccessManager”，那么阶段 1 已经足够。

