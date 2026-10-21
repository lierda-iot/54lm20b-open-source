# MK8000 Aliro BLE 消息处理移植说明

本文档记录对 QM35 `aliro_uwb_adapter` 协议实现的调研结论，作为 MK8000
`_HandleBleMessage` 及相关入口移植的依据。**结论层面的分析，尚未开始移植协议层代码。**

---

## 1. 核心结论

- MK8000 与 QM35 一样，**必须在主机（host）软件里完整跑 Aliro M1–M4 安全测距协商状态机**。
  UWB 模组本身不解析 BLE 协议。
- 依据：MK8000 的 `uh_aliro_params_t`（`src/host/easy_intf.h`）里的字段，正是 M2/M4
  协商之后才能确定的参数（channel、slot_dur、ps_combo、sts_idx、ci、hop_mode_key…）。
  因此不能在协商前就用硬编码默认值去 `uh_sess_aliro_init()`。
- QM35 用的 `aliro_uwb_adapter` 库**与 cherry 强耦合**（私有头 `#include "cherry/cherry.h"`，
  内部保存 `struct cherry_ccc_aliro_session_config`）。MK8000 代码树没有 cherry，
  **该库无法直接链接**，只能把「协议层（TLV 解析/构造 + 状态机）」移植过来，
  后端替换为 `uh_sess_aliro_init` / `uh_sess_start` / `uh_sess_stop`。

---

## 2. 协议状态机

M1–M4 交换（门锁作为 Responder/被控端）：

```
CREATED
   │  _InitiateRangingSession → aliro_uwb_session_init_setup()
   │  构造 M1，transmit(M1)
   ▼
M1_SENT
   │  收到 M2 → 解析并校验 M2_MASK → 构造 M3 → transmit(M3)
   ▼
M3_SENT
   │  收到 M4 → 解析并校验 M4_MASK → compute_initiation_time()
   │           → session_init()（对 MK8000 = 填 uh_aliro_params_t + uh_sess_aliro_init + uh_sess_start）
   ▼
RANGING  ⇄  SUSPEND_REQ_SENT / SUSPENDED / RESUME_REQ_SENT
```

- M1（0x00）：门锁发起，携带 config_ids[]、pulse_shape_combos[]、channel_bitmask、session_id。
- M2（0x01）：对端回参数子集（M2_MASK）。
- M3（0x02）：门锁回 ran_multiplier、chaps_per_slot、responder_nodes=1、slots_per_round=12、
  sync_code_index_bitmask、hopping_config_bitmask、mac_mode。
- M4（0x03）：对端下发最终定时参数（M4_MASK），收到后即可编程硬件、启动测距。

---

## 3. TLV 报文格式

```
+----------+------------+------------------+
| protocol | message_id | length (2B, BE)  |   ← 4 字节头
+----------+------------+------------------+
| attr_id  | attr_len   | value (BE)       |   ← 属性，可重复
+----------+------------+------------------+
| ...                                       |
```

- protocol 类型：AP=0、UWB_RANGING_SERVICE=1、NOTIFICATION=2、SUPPLEMENTARY=3、THIRD_PARTY=4。
- message_id：M1=0x00, M2=0x01, M3=0x02, M4=0x03, SUSPEND_REQ=0x04, SUSPEND_RESP=0x05,
  RESUME_REQ=0x06, RESUME_RESP=0x07。
- 长度与多字节 value 均为**大端（big-endian）**。
- 属性 ID：CONFIG_ID=0x00, PULSE_SHAPE=0x01, SESSION_ID=0x02, CHANNEL_BITMASK=0x03,
  RAN_MULT=0x04, SLOT_BITMASK=0x05, SYNC_CODE_BITMASK=0x06, SYNC_CODE_INDEX=0x07,
  HOPPING_BITMASK=0x08, CHAPS_PER_SLOT=0x09, RESPONDER_NODES=0x0A, SLOTS_PER_ROUND=0x0B,
  STS_INDEX0=0x0C, UWB_TIME0=0x0D, HOP_MODE_KEY=0x0E, MAC_MODE=0x0F, VENDOR=0x10, STATUS=0x11。
- STATUS：ACCEPT=0, REJECT=1。

### 必选属性掩码
- **M2_MASK**（收 M2 必须齐全）：CONFIG_ID, PULSE_SHAPE, CHANNEL_BITMASK, SYNC_CODE_BITMASK,
  RAN_MULT, SLOT_BITMASK, HOPPING_BITMASK。
- **M4_MASK**（收 M4 必须齐全）：STS_INDEX0, UWB_TIME0, HOP_MODE_KEY, SYNC_CODE_INDEX。

---

## 4. 参数映射表

协商得到的参数，先落到 `ccc_aliro_config`（QM35），移植时改为落到 `uh_aliro_params_t`（MK8000）。

| 来源报文 | Aliro 属性 | 解析规则 | ccc_aliro_config 字段 | uh_aliro_params_t 字段 |
|---|---|---|---|---|
| M2 | CONFIG_ID | 直取 | uwb_config_id | cfg_id |
| M2 | PULSE_SHAPE | 直取 | pulse_shape_combo | ps_combo |
| M2 | CHANNEL_BITMASK | 0x01→5, 0x02→9 | channel | channel |
| M2 | RAN_MULT | ranging_duration_ms = 96 × max(recv, min_ran) | ranging_duration_ms | rng_dur |
| M2 | SLOT_BITMASK | slot_duration = 400 × chaps_per_slot | slot_duration | slot_dur |
| M2 | HOPPING_BITMASK | 置 hopping_mode + config_bitmask | hopping_mode | hop_mode |
| M3(默认) | SLOTS_PER_ROUND | 默认 12 | slot_per_rr | slots_per_rr |
| M3 | MAC_MODE | 来自 reader 配置 | mac_mode | mac_mode |
| M4 | STS_INDEX0 | 直取 | sts_index | sts_idx |
| M4 | UWB_TIME0 | compute_initiation_time：offset==0 则 0，否则累加 time_offset | uwb_time_us | initiation_time |
| M4 | HOP_MODE_KEY | 直取 | hop_mode_key | hop_mode_key |
| M4 | SYNC_CODE_INDEX | 直取 | sync_code_index | ci |
| 配置阶段 | — | URSK | ursk | sess_key |
| 配置阶段 | — | 协议版本 | selected_protocol_version | rng_proto_ver |

> 备注：`no_of_cntrlee` 固定 1（responder_nodes=1）；`dev_type`/`priority`/`near_prox`/`far_prox`/
> `max_meas`/`aoa_req` 等属于本地固定配置，不参与 BLE 协商。

---

## 5. 入口函数对应关系（QM35 → MK8000）

| MK8000 入口 | QM35 对应 | 应做的事 |
|---|---|---|
| `_ConfigureRangingSession` | `aliro_uwb_session_create` + `set_ursk` + `set_protocol_version` + `AddSession` | 仅保存 session_id / URSK / 协议版本到 `mSession`，**不碰硬件**。当前实现里过早调用 `uh_sess_aliro_init` 需删除。 |
| `_InitiateRangingSession` | `aliro_uwb_session_init_setup` | 校验 state==CREATED，构造 M1 并经回调发送，state→M1_SENT。当前实现直接 `uh_sess_start` 是错的。 |
| `_HandleBleMessage` | `aliro_uwb_session_message_handle` | 校验头/长度，按 message_id 分派：M2→构造并发 M3；M4→填 `uh_aliro_params_t` + `uh_sess_aliro_init` + `uh_sess_start`。当前实现只是打日志 + 发硬编码 23 字节负载，需整体替换。 |
| `_SuspendRangingSession` | `aliro_uwb_session_suspend` | 构造 SUSPEND_REQ 并发送。 |
| `_ResumeRangingSession` | `aliro_uwb_session_resume` | 构造 RESUME_REQ 并发送。 |
| `_TerminateRangingSession` | `aliro_uwb_session_stop` | `uh_sess_stop` / `uh_sess_deinit`。 |

BLE 发送统一走 `mCallbacks.mBleMessageTransmit`（对应 QM35 的 `TransmitBleMessage`）。

---

## 6. 移植工作量清单（待授权后执行）

1. 移植 TLV 解析/构造：`aliro_uwb_msg.c` / `aliro_uwb_msg_builder.c` / `aliro_uwb_msg_spec.h`
   （去掉对 cherry 的依赖，value 落到本地参数结构）。
2. 移植状态机：`aliro_uwb_session.c` 的 `init_setup` / `message_handle` /
   `handle_m2` / `handle_m4` / `suspend` / `resume`。
3. 后端替换：`session_init()` → 填 `uh_aliro_params_t` + `uh_sess_aliro_init` + `uh_sess_start`。
4. 改造 MK8000 四个入口函数（见第 5 节），删除 `_ConfigureRangingSession`/`_InitiateRangingSession`
   里过早的硬件初始化与硬编码默认参数。
5. `_HandleBleMessage` 替换硬编码 23 字节负载逻辑。
