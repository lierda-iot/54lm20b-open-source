## UWB Design
 
### 目标
 1. 基于本项目，将nrf54l15 cpuapp通过串口uart20驱动MK8000 UWB模块实现Aliro UWB功能作为模块加入到nRF Door Lock and Access Control 中。
 2. 可通过connfig配置UWB模块的参数，如UART波特率、缓冲区大小等。

### 设计
 1. 基于串口驱动MK8000 UWB模块
 2. Aliro UWB协议栈是在UWB模组中实现运行的，不需要mcu做协议实现，只需要通过串口与UWB模组通信即可。通信的的例程见zephyr_app/plat/_uh_port_uart.c,这里包含了接收到串口数据的处理。

### 系统架构
```
手机 App (BLE 连接)
     ↓
     BLE NUS (Nordic UART Service)
     ↓
[主控 MCU: nRF52840 / Atmosic AT34]
  - Zephyr RTOS
  - BLE 协议栈 (接收测距请求)
  - UCI Host 库 (会话管理、消息编解码)
     ↓
     UART @ 921600 baud (UCI 协议)
     ↓
[MKSEMI MK8000 UWB 子系统]
  - 处理 UWB 物理层/MAC 层
  - 执行 FiRa/CCC/Aliro 测距
```

### 参考代码
参考代码路径：../zephyr_app/plat

| 模块 | 功能 |
|------|------|
| plat/_uh_port_uart.c | UART 驱动：负责与 MK8000 之间的 UCI 帧传输 |
| plat/uh_port.c | 平台抽象层：内存管理、临界区、系统时钟 |
| plat/uh_intf_cfg.h | 接口配置：UART/SPI 选择、波特率、缓冲区大小 |

### 注意事项
 1. 本项目如果开启CONFIG_DOOR_LOCK_BLE_UWB的config用到的是QW系列的UWB模组，然后我的硬件平台nrf54l15不支持这个平台，所以在开发开发MK8000 uwb模组时如果有用到uwb的共同的代码区域，是否会影响到编译不成功的问题，需要检查一下。因为我手上只有nrf54l15 cpuapp，所以只能在nrf54l15上测试。
