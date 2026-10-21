# matter-aliro-door-lock-app 使用说明书

> 首次搭建环境请先阅读 [中文快速上手说明](../../README_zh-CN.md)。下文按键、LED、配网码和手机流程为既有参考；当前 nRF54L15 overlay 禁用了部分按键 / LED，配网信息请以本次构建的 factory data 为准，数字钥匙还需兼容的控制端支持。

## 一、硬件按键

| 按键 | 功能 |
|------|------|
| **Button 1** | 短按：启动 BLE Matter commissioning 广播（60分钟） / 长按：恢复出厂设置 |
| **Button 2** | 切换锁状态（锁 ↔ 解锁） |
| **Button 3** | 切换 DFU SMP 广播（仅 `CONFIG_DOOR_LOCK_DFU_SMP_SERVICE` 启用时有效） |
| **Button 4** | 未使用 |

## 二、LED 指示

| LED | 状态 | 含义 |
|-----|------|------|
| **LED1** | 闪烁 | BLE 广播/配网中 |
| **LED1** | 常亮 | 已连接 Matter 网络 |
| **LED2** | 常亮 | 门锁已上锁 |
| **LED2** | 灭 | 门锁已解锁 |
| **LED2** | 快闪（50ms） | 上锁/解锁动作执行中 |

## 三、配网流程

### 前置条件

- iPhone iOS 16.0+
- Apple Home App
- Thread Border Router（HomePod Mini 或 Apple TV 4K）

### 步骤

1. **烧录固件**，设备上电启动
2. **按 Button 1** 启动 Matter BLE commissioning 广播
3. 打开 **Apple Home App** → 添加配件
4. 扫描 QR 码：`MT:8IXS1S0.03HLGB44O00`（或手动输入配对码 `25028318339`）
5. Apple Home 通过 BLE → Thread 完成 commissioning
6. 配网成功后，Apple 通过 Matter Aliro Cluster 调用 `SetAliroReaderConfig()`：
   - 设置 Reader Signing Key（PrivateKey）
   - 设置 Group Identifier
   - 设置 Group Resolving Key（BLE+UWB 专用）
7. 设备收到后调用 `UpdateAliroState()` → `AliroStart()`：
   - 启动 NFC 监听
   - 启动 Aliro BLE 广播（`AliroDL`）

### 配网完成标志

- 日志出现：`SetAliroReaderConfig called`
- 日志出现：`Aliro BLE advertising started`
- iPhone 钱包自动生成门锁卡片

## 四、BLE+UWB 解锁流程

### 触发条件

- 门锁已上锁
- iPhone 在后台扫描到匹配的 Aliro BLE 广播
- 无需手动操作，自动触发

### 流程

```
iPhone (Wallet) ─── BLE 连接 ───→ AliroDL (门锁)
       │                                  │
       ├── 交换 UWB Ranging 参数 ──────────┤
       │   (Session ID, URSK, Protocol)    │
       │                                   │
       │         ConfigureRangingSession() │
       │         InitiateRangingSession()  │
       │                                   │
       ├── UWB Ranging ←─── MK8000 ───────┤
       │   (每 96ms 一次)                   │
       │                                   │
       └── 距离 < 150cm → LockAction(Unlock)
```

### 预期日志

```
ConfigureRangingSession: id=0x..., proto=0x...
Ranging session configured successfully
InitiateRangingSession: id=0x...
RANGE_DATA_NTF → distance: XXX cm
LockAction: Unlock
```

## 五、Shell 命令

| 命令 | 功能 |
|------|------|
| `dl info` | 显示 Aliro 版本和 NFC 芯片型号 |
| `dl btaddr` | 显示 BLE 地址 |
| `dl kpersistent list` | 列出已存储的 access credential |
| `reader identifier` | 查看/设置 Reader Identifier |
| `reader private_key list` | 查看 Reader Public Key |
| `reader group_id` | 查看/设置 Group Identifier |
| `reader group_resolving_key` | Group Resolving Key 管理 |

## 六、编译与烧录

完整的 NCS v3.4.0、工具链与 west 安装步骤见 [中文快速上手说明](../../README_zh-CN.md)。以下命令在 NCS v3.4.0 工具链终端执行：

```bash
cd /home/rogen/ncs/v3.4.0
west build --sysbuild \
  -b nrf54l15dk/nrf54l15/cpuapp \
  -s /home/rogen/zephyrproject/Aliro_demo/ncs-door-lock-and-access-control/applications/matter-aliro-door-lock-app \
  -d /home/rogen/zephyrproject/Aliro_demo/build/matter_aliro \
  --pristine
```

烧录完整 sysbuild 构建：

```bash
west flash -d /home/rogen/zephyrproject/Aliro_demo/build/matter_aliro
```

说明：
- 必须使用 `--sysbuild`，同时生成 MCUboot、Matter factory data 和应用。
- 应用已自动添加本仓库模块路径，无需额外传入模块参数。
- 当前仓库未提供 `no_mcuboot` 配置，不能直接使用 `-DFILE_SUFFIX=no_mcuboot`。

## 七、风险与常见错误

### 1. SetAliroReaderConfig 未被调用

- **现象**：配网成功但钱包无卡片，BLE 广播中 Identifier 不正确
- **原因**：Matter Aliro Cluster 未正确启用或 Apple 端不支持当前配置
- **排查**：日志中搜索 `SetAliroReaderConfig called`

### 2. BLE 广播存在但 iPhone 不连接

- **现象**：nRF Connect 能扫到 `AliroDL`，但 iPhone 无反应
- **原因**：广播中的 Group Identifier 与 iPhone 钱包存储的不匹配
- **排查**：对比广播 Service Data 中的前 16 字节与 `SetAliroReaderConfig` 传入的 `groupIdentifier`

### 3. PrivateKey 不持久化

- **现象**：每次重启都打印 `Auto-provisioned Reader private key`
- **原因**：PSA key lifetime 未设置为 PERSISTENT
- **后果**：重启后 key 变化 → 与 iPhone 存储的 Public Key 不匹配 → 签名验证失败

### 4. Thread 网络不稳定

- **现象**：`operational discovery failed: 32`
- **原因**：Thread Border Router 不可达或 OpenThread 节点掉线
- **影响**：不影响 Aliro NFC/BLE+UWB 解锁，只影响 Matter 远程控制

### 5. NFC 初始化失败

- **现象**：`RFAL: NFC initialization failed`，SPI 读取返回 0xFF
- **原因**：P2.6 电源开关后缺少延时 / SPI 频率过高（飞线场景降至 1MHz）
- **修复**：ncs_pal_gpio.c 加 20ms 延时，overlay SPI 频率降低

### 6. 擦除 flash 后需重新配网

- **擦除 flash 会清除**：Matter 配网信息、Reader credentials、access documents
- **需要**：从 Apple Home 删除设备 → 重新添加
