# CDC ACM 与 LOG 分层

```text
应用打印：kernel/lierda_api/liot_log/liot_log.c/.h
Zephyr LOG/printk 接入：kernel/lierda_api/liot_log/liot_log_zephyr.c
                       ↓
通用收发：driver/cdc_acm/liot_cdc_acm.c/.h
                       ↓
Zephyr 适配：kernel/port/zephyr/liot_cdc_acm_port.c/.h
                       ↓
Zephyr USB device next / CDC ACM UART API
```

以上路径相对 `component/`。CDC ACM 是单实例通用传输，管理 TX 队列、原始字节流、连接状态、收发计数；port 负责 USB 描述符、USB 初始化、DTR、RX 环形缓冲、回调、工作线程和同步。LOG 只提供等级过滤、时间戳、标签、格式化和日志截断；没有单独的 LOG driver 或 LOG port。固定传输采用直接调用，不额外创建设备操作表。

## 接入

应用 CMake 按需加入 `component/driver` 和 `component/kernel`；后者有共享 `main`，应用提供 `user_main()` 及对应 `user_main.h`。若应用已有自己的 main，则按这两个 CMake 的条件加入相关源码，避免重复 main。

应用 Kconfig 接入 `component/Kconfig`，或单独接入以下两个文件后接入 `Kconfig.zephyr`：

```text
component/driver/cdc_acm/Kconfig
component/kernel/lierda_api/liot_log/Kconfig
```

设备树为唯一的 CDC ACM 节点设置别名：

```dts
/ {
    aliases {
        liot-cdc-acm-uart = &cdc_acm_uart0;
    };
};
&zephyr_udc0 {
    status = "okay";
    cdc_acm_uart0: cdc_acm_uart0 {
        compatible = "zephyr,cdc-acm-uart";
        tx-fifo-size = <1024>;
        rx-fifo-size = <256>;
    };
};
```

还须按板卡设置 USB/供电、删除 UART console 相关 chosen 属性、释放冲突引脚。BADGE 的 USB 来自 CON1，VBUS 路径经过 nPM1300；其 Type-C 检测由 PMIC 负责，不能沿用 DK 的 BC1.2 配置。上述片段不替代完整板级 overlay。

使用 LOG 的配置示例：

```ini
CONFIG_OPENSDK_LOG=y
# 自动选择 OPENSDK_CDC_ACM；仅使用原始收发时可只开启后者。
CONFIG_CDC_ACM_SERIAL_INITIALIZE_AT_BOOT=n
CONFIG_USBD_MSG_DEFERRED_MODE=y
CONFIG_USBD_CDC_ACM_WORKQUEUE=n
CONFIG_USBD_CDC_ACM_LOG_LEVEL_OFF=y
CONFIG_UART_CONSOLE=n
CONFIG_CONSOLE=n
CONFIG_STDOUT_CONSOLE=n
CONFIG_LOG=y
CONFIG_LOG_MODE_DEFERRED=y
CONFIG_LOG_PRINTK=y
CONFIG_PRINTK=y
CONFIG_LOG_BACKEND_UART=n
CONFIG_LOG_BACKEND_RTT=n
CONFIG_LOG_BACKEND_SHOW_COLOR=n
CONFIG_LOG_BUFFER_SIZE=4096
CONFIG_LOG_PROCESS_THREAD_STACK_SIZE=2048
CONFIG_MAIN_STACK_SIZE=4096
CONFIG_SYSTEM_WORKQUEUE_STACK_SIZE=2048
# BADGE 日志验证使用 Full-Speed。
CONFIG_UDC_DRIVER_HIGH_SPEED_SUPPORT_ENABLED=n
CONFIG_USBD_MAX_SPEED_FULL=y
```

LOG 初始化不再传设备对象：

```c
#include "liot_log.h"

const liot_log_config_t config = {.level = LIOT_LOG_INFO};
int rc = liot_log_init(&config);
if (rc)
{
    return rc;
}
LIOT_LOG_INF("npm1300", "initialization complete");
```

只使用 CDC ACM 时，包含 `liot_cdc_acm.h` 并调用 `liot_cdc_acm_init()`、`liot_cdc_acm_write()`、`liot_cdc_acm_read()`。它不依赖 LOG，可传包含零字节的二进制数据，不添加时间戳或换行。多个使用方共用一次初始化和一个 TX 队列；成功初始化后的 CDC init 可重复调用。

## 行为与边界

- 默认 TX 块最大 256 字节、队列深度 32、每块 FIFO 提交超时 50 ms，RX 环形缓冲 1024 字节。参数统一为 `OPENSDK_CDC_ACM_*`。LOG 的记录长度和 Zephyr backend 开关保留在 `OPENSDK_LOG_*`。
- 写入会复制数据；返回 0 表示已排队。支持初始化前缓存及未打开串口时缓存。队满拒绝新块，锁忙立即返回；CDC 超大数据返回 `-EMSGSIZE`，日志超长则标记截断。
- USB 初始化不等待主机。枚举完成、DTR 打开且未挂起后发送。电脑串口软件应打开 DTR；波特率是 CDC 线路编码，不改变 USB 链路速度。
- `flush` 有限等待调用时首次取得的队列快照；0 超时只检查状态。成功表示该快照已处理，传输失败也会出队，应检查错误/丢弃计数。native FIFO 已接受不等于电脑已收到；断线时 native FIFO 中的数据仍可能丢失或在重连后输出。
- 部分提交或发送失败的块计为错误并丢弃，不重发，避免重复前缀；尚未尝试发送的离线队列保留。
- RX 为非阻塞单消费者字节流。空缓冲返回 `-EAGAIN`，未连接返回 `-ENOTCONN`。会话改变清空旧 RX；溢出丢弃新字节并累计计数。主机应等设备提示后再发命令；协议分帧、校验、应答及命令解析由上层实现。
- LOG 过滤仅作用于日志，不影响原始 CDC 写入。LOG 统计中的传输计数来自共用 CDC 队列，包含其他使用方；`truncated_records` 仅统计日志截断。
- 公共操作用于线程上下文，ISR 写入返回 `-EWOULDBLOCK`。Zephyr backend 只支持 deferred 模式；panic 时停止接收该 backend 的日志，不等待 USB。
- native CDC 的内部日志必须关闭：SDK 在 FIFO 发送时会生成 INFO，转发回同一 CDC 会造成循环输出。USB 消息和 CDC 回调共用系统工作队列，不启用第二个 CDC workqueue，也不启用启动自动 USB 初始化。

## 验证

```sh
component/driver/cdc_acm/tests/run_host.sh
```

分别构建不含 LOG 的 CDC 驱动测试，以及 CDC + LOG 测试，使用 AddressSanitizer / UndefinedBehaviorSanitizer。覆盖二进制复制、启动缓存、满队列、断线重连、RX 包装、超时、部分发送、ISR 拒绝，以及 LOG 的过滤、格式和截断。

本次使用临时应用在 NCS v3.4.0 / nrf54lm20dk/nrf54lm20b/cpuapp 上验证 CDC + LOG、仅 CDC 的编译链接，并回归现有 dzbj。未恢复工作区中已删除的 driver_log 例程。实板 USB 枚举、DTR、收发、拔插及 PMIC 供电仍需接硬件验证。

新改 C 代码的控制语句使用独立语句行和独立大括号，不保留单行 if；函数和文件内状态使用所属模块前缀，参见 `rules/PROJECT_GUIDE.md`。
