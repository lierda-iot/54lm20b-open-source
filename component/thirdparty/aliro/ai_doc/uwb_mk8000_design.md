# MK8000 UWB 模块集成设计方案

## 一、整体思路

将 MK8000 UWB 模块作为一个独立子系统，通过 nRF54L15 的 UART20 接口与之通信。Aliro UWB 协议栈运行在 MK8000 内部，MCU 侧只需要实现 UCI（UWB Command Interface）消息的收发和会话管理。

## 二、模块划分

### 1. UART 传输层
- 基于 Zephyr UART async API 实现与 MK8000 的数据收发
- 参考 `_uh_port_uart.c` 的帧接收处理逻辑
- 支持 UCI 帧的拆包/组包

### 2. 平台适配层
- 参考 `uh_port.c`，适配内存分配、临界区保护、系统时钟等基础设施
- 对接 Zephyr 的 k_malloc / k_mutex / k_uptime_get 等接口

### 3. Kconfig 配置层
- 提供 `CONFIG_UWB_MK8000` 总开关
- 可配置 UART 波特率（默认 921600）、RX/TX 缓冲区大小、超时时间等
- 通过 `uh_intf_cfg.h` 风格的宏映射到 Kconfig 值

## 三、集成到 Door Lock 项目的方式

1. **新增目录**：在项目中创建 `src/uwb/` 目录，放置 UART 驱动封装和平台适配代码
2. **DTS overlay**：在 devicetree 中声明 uart20 节点，绑定引脚和波特率
3. **CMake 集成**：通过 `if(CONFIG_UWB_MK8000)` 条件编译 UWB 相关源文件
4. **与 BLE 的对接**：BLE 侧收到 Aliro 测距请求后，通过内部消息队列传递给 UWB 子系统，UWB 子系统通过 UART 下发 UCI 命令给 MK8000

## 四、数据流

```
BLE (Aliro请求) → 内部消息队列 → UCI Host (编码) → UART TX → MK8000
MK8000 (测距结果) → UART RX → UCI Host (解码) → 回调通知 → BLE 响应
```

## 五、关键设计点

| 项目 | 方案 |
|------|------|
| UART 模式 | Zephyr async API（DMA），避免中断丢包 |
| 帧同步 | 复用参考代码的 UCI 帧头检测逻辑 |
| 线程模型 | 独立 UWB 工作线程，通过 k_msgq 与 BLE 线程通信 |
| 错误恢复 | UART 超时重传 + MK8000 硬件复位引脚控制 |
| 低功耗 | 空闲时关闭 UART 时钟，通过 GPIO 唤醒 MK8000 |

## 六、建议的 Kconfig 选项

- `CONFIG_UWB_MK8000` — 总开关
- `CONFIG_UWB_MK8000_UART_BAUD_RATE` — 波特率，默认 921600
- `CONFIG_UWB_MK8000_UART_RX_BUF_SIZE` — 接收缓冲区，默认 1024
- `CONFIG_UWB_MK8000_UART_TX_BUF_SIZE` — 发送缓冲区，默认 512
- `CONFIG_UWB_MK8000_THREAD_STACK_SIZE` — UWB 线程栈大小
- `CONFIG_UWB_MK8000_THREAD_PRIORITY` — UWB 线程优先级

## 七、代码隔离与兼容性设计

### 7.1 问题分析

现有项目的 `CONFIG_DOOR_LOCK_BLE_UWB` 配置针对 **QW 系列 UWB 模组**，而 nRF54L15 平台不支持该模组。新增 MK8000 支持时，需要避免：
1. QW 和 MK8000 的代码冲突
2. nRF54L15 误编译 QW 相关代码导致失败
3. 共用代码区域的条件编译混乱

### 7.2 隔离策略

#### 1. 独立的 Kconfig 选项

```
CONFIG_DOOR_LOCK_BLE_UWB          # 原有 QW 系列总开关
  └─ CONFIG_UWB_QW_SERIES          # QW 模组专用（新增子选项）

CONFIG_UWB_MK8000                  # MK8000 模组专用（新增独立选项）
```

两者互斥，通过 `depends on` 和 `choice` 确保只能选其一。

#### 2. 目录结构隔离

```
src/uwb/
├── common/                # 共用代码（UCI 基础定义、错误码等）
│   ├── uwb_common.h
│   └── uci_defs.h
├── qw/                    # QW 系列专用
│   ├── Kconfig.qw
│   ├── CMakeLists.txt
│   └── qw_driver.c
└── mk8000/                # MK8000 专用
    ├── Kconfig.mk8000
    ├── CMakeLists.txt
    ├── mk8000_uart.c
    └── mk8000_port.c
```

#### 3. CMakeLists.txt 条件编译

```cmake
if(CONFIG_DOOR_LOCK_BLE_UWB)
  if(CONFIG_UWB_QW_SERIES)
    add_subdirectory(src/uwb/qw)
  endif()
endif()

if(CONFIG_UWB_MK8000)
  add_subdirectory(src/uwb/mk8000)
  add_subdirectory(src/uwb/common)  # MK8000 也需要 common
endif()
```

#### 4. 头文件保护

共用头文件中使用细粒度宏：

```c
// uwb_common.h
#if defined(CONFIG_UWB_QW_SERIES)
  #include "qw_specific.h"
#elif defined(CONFIG_UWB_MK8000)
  #include "mk8000_specific.h"
#endif
```

### 7.3 验证方案

| 测试场景 | 配置 | 预期结果 |
|----------|------|----------|
| 场景1 | CONFIG_UWB_MK8000=y | 只编译 mk8000/ 和 common/，QW 代码不参与 |
| 场景2 | CONFIG_DOOR_LOCK_BLE_UWB=y + CONFIG_UWB_QW_SERIES=y | 只编译 qw/，MK8000 代码不参与 |
| 场景3 | 两者都关闭 | UWB 相关代码完全不编译 |
| 场景4 | 同时开启（不允许） | Kconfig 报错互斥冲突 |

### 7.4 开发阶段检查清单

在 nRF54L15 上开发 MK8000 时，每次编译前确认：

- ✅ `CONFIG_DOOR_LOCK_BLE_UWB` 保持关闭（或改为 `CONFIG_UWB_QW_SERIES` 子选项）
- ✅ `CONFIG_UWB_MK8000=y` 单独开启
- ✅ 编译日志中没有 `qw_driver.c` 或 QW 相关符号
- ✅ 链接时只包含 `mk8000_*.o` 和 `uwb_common.o`

### 7.5 风险点

- **共用代码的依赖性**：如果现有 QW 代码已经侵入 BLE 或其他模块，需要先提取出统一的 UWB 抽象层
- **设备树冲突**：确保 QW 和 MK8000 使用不同的 UART 节点别名（如 `&uart_qw` vs `&uart_uwb`）

## 八、参考代码

参考代码路径：`../zephyr_app/plat`

| 模块 | 功能 |
|------|------|
| plat/_uh_port_uart.c | UART 驱动：负责与 MK8000 之间的 UCI 帧传输 |
| plat/uh_port.c | 平台抽象层：内存管理、临界区、系统时钟 |
| plat/uh_intf_cfg.h | 接口配置：UART/SPI 选择、波特率、缓冲区大小 |

## 九、总结

本设计方案保持了 MK8000 负责协议栈、MCU 只做透传控制的架构，集成复杂度较低。核心工作量在：
1. UART 传输层的 Zephyr 适配
2. UCI 帧处理逻辑的移植
3. 与现有 QW 代码的隔离和互斥处理

通过严格的条件编译和目录隔离，确保在 nRF54L15 平台上可以独立开发和测试 MK8000 模块，不受 QW 代码影响。
