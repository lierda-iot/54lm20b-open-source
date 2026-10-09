# dzbj_demo 项目工作总结

## 一、项目概述

将 L_CT4IT02_1698W 工程中的 GC9B72 显示屏 + BL6178 触摸 + LVGL 8.3.9 移植到 Zephyr RTOS，运行在 nRF54LM20DK (nrf54lm20b/cpuapp) 开发板上。

- 主控：nRF54LM20B (Cortex-M33F, 128MHz, 511KB SRAM)
- 显示：GC9B72, 360x360, RGB565, sQSPI Quad 模式 64MHz
- 触摸：BL6178, I2C (0x2C), 400kHz
- 背光：PWM21, P3.4
- UI 框架：外挂 LVGL 8.3.9 + NXP GUI Guider 生成代码

---

## 二、已完成的工作

### 2.1 设备树 overlay 配置

文件：`boards/nrf54lm20dk_nrf54lm20b_cpuapp.overlay`

- sQSPI pinctrl 配置（Port 2 固定引脚 P2.0-P2.5, FLPR VPR 控制）
- FLPR VPR 协处理器节点配置
- sQSPI 保留内存节点 (0x2007C000, 16KB)
- 禁用原 spi00 上的 mx25r64 flash
- I2C22 配置（P1.14 SDA, P1.15 SCL, 400kHz）
- PWM21 背光启用
- LCD GPIO 引脚定义（RST=P2.7, LDO_EN1=P1.20, LDO_EN2=P1.21）
- 触摸 GPIO 引脚定义（RST=P1.11）
- aliases 节点

### 2.2 GC9B72 显示驱动

文件：`src/display/gc9b72.c` / `gc9b72.h`

- sQSPI (MSPI API) 通信：初始化命令 1-1-1 单线模式，像素数据 1-1-4 Quad 模式
- 完整的初始化寄存器序列（0xFE/0xEF 命令模式 → 寄存器配置 → Sleep Out → Display On）
- LVGL 显示驱动注册（360x360, 单全帧缓冲, 32 位对齐）
- flush 回调：CASET + RASET 设窗口 → 0x32 指令 Quad 写像素
- PWM 背光控制 + gc9b72_set_brightness() 运行时调节接口

### 2.3 BL6178 触摸驱动

文件：`src/touch/bl6178.c` / `bl6178.h`

- I2C 通信：寄存器定义来自 liot_tpDev_BL6178.c
- GPIO 中断（P1.10 下降沿） → k_work 提交到工作队列 → I2C 读取
- 延迟释放（deferred release）逻辑：解决 LVGL 滑动松手坐标问题
- k_msgq 消息队列传递触摸数据，只保留最新坐标避免滑动延迟
- LVGL 输入设备注册

### 2.4 主程序与构建配置

- `src/main.c`：lv_init → gc9b72_init → gc9b72_lvgl_register → bl6178_init → bl6178_lvgl_register → setup_ui → lv_task_handler 主循环
- `prj.conf`：MSPI/GPIO/I2C/PWM/PM 配置，堆内存 280KB
- `CMakeLists.txt`：外挂 LVGL 8.3.9 源码 + GUI Guider 生成代码

---

## 三、遇到的问题与解决方案

### 问题1：初始化卡在 gpio_pin_set_dt(&lcd_rst) 不返回

**现象**：日志输出 "Hardware reset done1" 后程序卡死，不再有后续日志。

**根因**：LCD RST 引脚在 P2.7（Port 2），而 Port 2 由 FLPR VPR 协处理器管理。在 FLPR 尚未完全初始化时调用 `gpio_pin_set_dt()` 操作 Port 2 的引脚，会导致 GPIO 驱动层等待 FLPR IPC 响应而永久阻塞。

**解决方案**：
1. 将 `device_is_ready(mspi_dev)` 检查移到所有 Port 2 GPIO 操作之前。MSPI 设备就绪意味着 FLPR VPR 固件已加载运行，此后操作 Port 2 GPIO 才安全。
2. 用 `gpio_pin_configure_dt(GPIO_OUTPUT_ACTIVE/INACTIVE)` 替代 `gpio_pin_set_dt()`，语义更清晰。

**正确的初始化顺序**：
```
LDO 使能 (Port 1, 安全) → MSPI 就绪检查 (等 FLPR 启动) → RST 操作 (Port 2) → MSPI 设备配置 → 初始化序列 → PWM 背光
```

### 问题2：PWM 背光与 Port 2 GPIO 资源冲突

**现象**：
- `pwm_set(flags=1)` (PWM_POLARITY_INVERTED) 后，下一步的 Port 2 GPIO configure 卡死
- `pwm_set(pulse != period, flags=0)` (非 100% 占空比) 后，同样卡死
- 只有 `pwm_set(period, period, 0)` (100% 占空比) 不会卡死

**根因**：nRF54LM20 上 PWM 与 FLPR VPR 共享外设互联总线。
- 100% 占空比：PWM 驱动当特殊情况处理，直接拉高引脚输出，PWM 计数器不启动，不占用 GPIOTE/DPPI 资源
- 非 100% 占空比：PWM 硬件真正启动（计数器运行 + GPIOTE 通道 + DPPI 链路），与 FLPR VPR 对 Port 2 的访问产生总线冲突
- 极性反转：触发引脚极性重配置，走 GPIOTE 路径，同样冲突

**解决方案**：
1. PWM 背光启动放在 gc9b72_init() 的最后一步——所有 Port 2 GPIO 操作完成之后
2. 永远不使用 `PWM_POLARITY_INVERTED`，如需反相效果用 `period - pulse` 数学方式实现
3. 运行时通过 `gc9b72_set_brightness()` 动态调节亮度是安全的（此时不再做 Port 2 GPIO configure）

### 问题3：Sleep Out 延时不足

**现象**：屏幕亮屏但可能显示异常。

**根因**：GC9B72 的 Sleep Out 命令 (0x11) 需要至少 120ms 等待内部电压稳定，原代码只等了 20ms。

**解决方案**：将 Sleep Out 后的延时从 20ms 改为 120ms。

---

## 四、关键约束备忘

| 约束 | 说明 |
|------|------|
| Port 2 GPIO 需 FLPR 就绪 | 操作 P2.x 引脚前必须确认 mspi_dev ready |
| PWM 与 Port 2 GPIO 互斥 | PWM 真正启动后不能再做 Port 2 GPIO configure |
| sQSPI 数据缓冲区对齐 | data_buf 必须 32 位对齐 |
| sQSPI 保留内存 | 16KB (0x2007C000-0x2007FFFF)，实际可用 SRAM ~495KB |
| PWM flags | 不要用 PWM_POLARITY_INVERTED，用数学方式反转占空比 |
| Sleep Out 延时 | GC9B72 0x11 命令后需 >= 120ms |

---

## 五、当前状态与待验证

- 代码可编译通过
- 初始化日志需验证：LDO → sQSPI ready → RST → mspi_dev_config → init sequence → backlight → complete
- 待验证：屏幕是否正确显示内容（颜色、方向）
- 待验证：触摸是否正常响应
- 待验证：LVGL GUI Guider 界面是否完整加载
