# Aliro UWB 测距调试记录

> 记录日期：2026-09-17 ~ 2026-09-21
> 目标：把 MK8000 的 Aliro BLE UWB 安全测距（M1→M2→M3→M4 + suspend/resume）移植进门锁固件，
> 用 MK8000 UCI Host SDK（`uh_sess_aliro_init` / `uh_sess_start`）作为射频后端。
> 协议层（TLV 解析/构建 + 状态机）在 host 软件 `aliro_proto.cpp`，从 QM35 的 `aliro_uwb_adapter` 移植。

---

## ★ 最终结果（2026-09-21）

**iPhone 17（iOS 27.0）+ MK8000 门锁固件 → Aliro UWB 测距 + 解锁成功。**

iPhone 13（iOS 26.2）未能成功，原因未深究（可能是该 iOS 版本的 Aliro 实现差异或 UWB 芯片兼容性）。
换用 iPhone 17（iOS 27.0）后，使用当前代码版本即可完成完整的 BLE 认证 → M1-M4 协商 → UWB 安全测距 → 近距判定 → 解锁 全流程。

---

## 二、解决问题的关键代码改动汇总

### 第一阶段：UCI 参数修正（2026-09-18）

参考厂商 Aliro 例程（`uh_example_aliro.c`）逐参数 diff，修正了 4 处 UCI 参数错误：

| # | 参数 | 原值(错) | 改后 | 影响 |
|---|---|---|---|---|
| 1 | `resp_part_cfg` | `0` | `OPS_ENABLE` | 0="不参与测距"→ ACTIVE 但零应答 |
| 2 | `rng_proto_ver` | `0x0009` | `0x0100` | 误用 BLE 协议版本，UCI 层固定 0x0100 |
| 3 | `resp_slot_idx` | `1` | `0` | 单 Controlee 应答 slot 0 |
| 4 | `mac_mode` 转译 | 原始 0/1 透传 | `0→0x00, 1→0x42` | UCI 枚举无合法值 1 |

文件：`uwb_impl.cpp` ProgramRadioFromNegotiation()

### 第二阶段：SDK bug 修复（2026-09-17）

| 文件 | 改动 |
|---|---|
| `src/host/easy_intf.c` ~L1102 | `uci_sess_aliro_final_data2_flag()` 原误传 `params->sts_idx`，改为 `params->final_data2_flag` |

### 第三阶段：对比 OpenAliro 成功 log 修正 M1/M3 协商参数（2026-09-20~21）

原厂提供了 MK8000 + OpenAliro 的成功测距 log（`mkaaoutlog/host1.txt` + `mkaaoutlog/MK8000.txt`），
逐项对比后发现 4 处差异并修正：

| # | 参数 | 原值 | 改后 | 文件 |
|---|---|---|---|---|
| 1 | `ALIRO_NUMBER_SLOTS_PER_ROUND_DEFAULT` | **8** | **12** | `aliro_proto.cpp:87` |
| 2 | M1 ConfigId 列表 | 0x0000 + 0x0001（模块全量） | **仅 0x0000** | `uwb_impl.cpp` DeviceCaps |
| 3 | M1 PulseShapeCombo 列表 | 0x00 + 0x01（模块全量） | **仅 0x00** | `uwb_impl.cpp` DeviceCaps |
| 4 | M3 SyncCodeIndexBitmask | 0xFFFFFFFF（模块全量） | **0x00000F00** | `uwb_impl.cpp` DeviceCaps |

其中 **slots_per_round (8→12) 是导致 0x0040（STS key 校验失败）的直接根因**：
该值是 KDF salt 的第 7 字段，与手机不一致 → dURSK → mURSK → sUBSK → STS 全链不同 → 每帧 0x0040。

### 验证结论

- MK8000 模组成功 log 首帧（SEQ 1）也会出现一次 0x0040，SEQ 3 起开始正常测距 — 这是正常的同步建立行为
- KDF 中间值 word[1]==word[2]（m_upsk1/d_ursk/d_udsk）在成功 log 中同样存在 — 是 MK8000 固件正常行为，非 bug
- MK8000 Case parameters `9 9 2 3 64 8 0 1 3 0 2` 在成功和失败 log 中完全一致

---

## 三、角色映射（规范 12.1.4，已确认正确）

| 轴 | 锁（Reader） | 手机（User Device） |
|---|---|---|
| BLE | Responder，**发 M1 / M3** | Initiator，**发 M2 / M4** |
| UWB | Responder，监听并回应 Poll | Initiator，发第一个 UWB Poll |
| UCI/CCC | **Controlee** | Controller |

---

## 四、KDF 密钥派生链（CCC DK 4.0.0 Figure 22-1）

```
BLE 认证 → URSK (32B, offset 128 of derived_keys)
    │  + 9-field RangingConfiguration salt
    │    (proto_ver, cfg_id, session_id, sts_index0,
    │     num_resp, ran_mult, slots_per_round, chaps_per_slot, ps_combo)
    ▼  KDF128 → Salt_128 → KDF256 → dURSK → mURSK → sUBSK → AES(STS_Index) → STS
```

**任何一个 salt 字段不匹配 → STS 全错 → 0x0040。**

Aliro 规范 Appendix 14.4 提供了 BLE→URSK 完整 KAT 测试向量（URSK = `c967a070...`）。
URSK→STS 的 KDF 定义在 CCC DK 4.0.0 section 22，Aliro 规范本身不包含该段的测试向量。

---

## 五、关键文件索引

- 协议状态机 / TLV：`aliro_proto.cpp`（BuildM1, HandleM2/BuildM3, HandleM4）、`aliro_proto.h`（Negotiated 结构）
- 射频编程：`uwb_impl.cpp` ProgramRadioFromNegotiation() — 设 dev_type=CONTROLEE，构建 uh_aliro_params_t
- UCI 打包：`src/host/easy_intf.c` uh_sess_aliro_init() — 将 params 打成 TLV 下发 SESSION_INIT + SET_APP_CONFIG
- 参数结构：`src/host/easy_intf.h` uh_aliro_params_t（27 个成员）
- 设备能力快照：`uwb_impl.cpp` UH_CORE_GET_CAPS_INFO 回调 — 已限制为 OpenAliro 兼容子集
- 原厂成功 log：`mkaaoutlog/host1.txt`（host 侧）+ `mkaaoutlog/MK8000.txt`（模组侧）
- 规范文本：`ai_doc/aliro_spec.txt`（12.1 在 7529–7913 行，Appendix 14.4 在 8855–8943 行）

### Phase 4：修复反复解锁 pnode 耗尽 ASSERT 崩溃

**问题**：反复 BLE 断连→重连→解锁数次后，MK8000 报 `add pnode failed:[0xff0b]` → ASSERT @ raw_intf.c:191

**根因**：`_TerminateRangingSession` 调用 `uh_sess_deinit`（异步）后立即 `mSession = {}`，不等 SDK 内部 `free_sess()` 完成。新 M1-M4 完成后 `uh_sess_aliro_init` 又分配 pnode，旧 pnode 累积导致内存耗尽。

**SDK 内部机制**：
- `uh_sess_deinit` 发 UCI 命令后立即返回
- `sess_deinit_handle`（DEINIT_RSP）只清理 bus pnode，**不调 free_sess**
- `sess_stat_ntf_handle`（SESSION_STATUS_NTF state=DEINIT）调 `free_sess()` — **唯一释放 sess_t + pnodes 的路径**
- **MK8000 固件不发送 SESSION_STATUS_NTF(DEINIT)**（与不发送 SESSION_STATUS_NTF(INIT) 同理）→ `free_sess` 永远不被调用 → sess_t + pnodes 泄漏

**修复**（两处改动）：

1. `src/host/uh_sess.c` `sess_deinit_handle`：当 DEINIT_RSP status=OK 时直接调 `free_sess()`（缓存 cb/id/handle 到局部变量避免 use-after-free）。与 `sess_init_handle` 中绕过缺失 STATUS_NTF(INIT) 的 workaround 对称。

2. `uwb_impl.cpp` `_TerminateRangingSession`：deinit 后 poll `HostSessionExists`（最多 500ms）确认 session 已从 SDK 链表移除。由于改动 1，通常首次 poll 即命中。

### 已排除的调查方向（不再需要）

- URSK 字节序问题 → 已排除（反序更差）
- initiation_time=0 → 确认正确（Responder 持续监听）
- max_rr_retry=0 → 确认正确（无限重试）
- UWB_Time0 强制归零 → 成功 log 中也是 initiation_time=0，确认正确
