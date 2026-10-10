# dzbj_demo 项目工作总结

更新日期：2026-10-10。依据当前工作区 Git diff、驱动代码及本次实机反馈整理。

## 一、项目概述

将 L_CT4IT02_1698W 工程中的 GC9B72 显示屏 + BL6178 触摸 + LVGL 8.3.9 移植到 Zephyr RTOS，运行在 nRF54LM20DK (nrf54lm20b/cpuapp) 开发板上。

- 主控：nRF54LM20B (Cortex-M33F, 128MHz, 511KB SRAM)
- 显示：GC9B72, 360x360, RGB565, sQSPI Quad 1-1-4；8MHz、32MHz 均已实机验证可行，当前源码配置为 32MHz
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
- LCD 复位引脚 RST=P2.7，低电平有效；屏幕由固定 3.3V 供电，当前没有软件控制的 LDO 引脚
- LCD_CS1=P2.5；LCD_CS2 不与 CS1 并接，具体接法参考模组资料及 `LCD_PINOUT.md`
- 触摸 GPIO 引脚定义（RST=P1.11）
- aliases 节点

### 2.2 GC9B72 显示驱动

文件：`src/display/gc9b72.c` / `gc9b72.h`

- sQSPI (MSPI API) 通信：初始化命令 1-1-1 单线模式，像素数据 1-1-4 Quad 模式
- 完整的初始化寄存器序列（0xFE/0xEF 命令模式 → 寄存器配置 → Sleep Out → Display On）
- LVGL 显示驱动注册（360x360，单个 360×40 像素局部绘制缓冲，32 位对齐；非全帧缓冲）
- 初始化及窗口寄存器写入：单线发送 `02 00 CMD 00 + 参数`，MSPI 命令长度 1 字节、地址长度 3 字节，地址为 `cmd << 8`
- 像素写入：单线头部 `32 00 2C 00`，随后四线 RGB565 数据；头部和像素合为一次 MSPI 事务，期间 CS 不释放
- `gc9b72_write_area()` 共用于 LVGL flush 和纯色填充，每块最多 8 行，逐块设置 CASET/RASET 窗口；坐标终点包含在内，全屏为 `(0,0)-(359,359)`
- 使用独立的 5760 字节、4 字节对齐的 `pixel_buf`，按 RGB565 高字节在前整理数据，兼容源缓冲的奇数像素偏移，不修改 LVGL 源缓冲
- 编译期要求 `LV_COLOR_DEPTH == 16`；当前 `LV_COLOR_16_SWAP=0`
- 显式设置 `MSPI_CPP_MODE_0`；传输失败记录错误，退出写屏后恢复单线模式；同步 flush 无论成功失败均调用 `lv_disp_flush_ready()` 释放 LVGL 缓冲
- PWM 背光控制 + gc9b72_set_brightness() 运行时调节接口

### 2.3 BL6178 触摸驱动

文件：`src/touch/bl6178.c` / `bl6178.h`

- I2C 通信：寄存器定义来自 liot_tpDev_BL6178.c
- GPIO 中断（P1.10 下降沿） → k_work 提交到工作队列 → I2C 读取
- 延迟释放（deferred release）逻辑：解决 LVGL 滑动松手坐标问题
- k_msgq 消息队列传递触摸数据，只保留最新坐标避免滑动延迟
- LVGL 输入设备注册

### 2.4 主程序与构建配置

- `src/main.c`：lv_init → gc9b72_init → 可选纯色测试 → gc9b72_lvgl_register → setup_ui → bl6178_init → 成功时 bl6178_lvgl_register → lv_task_handler 主循环
- `prj.conf`：MSPI/GPIO/I2C/PWM/PM 配置，堆内存 280KB
- `CMakeLists.txt`：外挂 LVGL 8.3.9 源码 + GUI Guider 生成代码
- 新增 `gc9b72_fill(uint16_t rgb565)`；`CONFIG_APP_LCD_COLOR_TEST=y` 时，LVGL 注册前依次填充红 `0xF800`、绿 `0x07E0`、蓝 `0x001F`，各保持 1 秒，绕过 LVGL 绘制但复用底层写屏路径
- 当前 `CONFIG_APP_SQSPI_TEST=n`，运行显示应用；纯色测试开启。`CONFIG_APP_SQSPI_TEST_FREQ=8000000` 仅影响独立 sQSPI 测试，不影响显示驱动频率

---

## 三、遇到的问题与解决方案

### 问题1：初始化卡在 gpio_pin_set_dt(&lcd_rst) 不返回

**现象**：日志输出 "Hardware reset done1" 后程序卡死，不再有后续日志。

**历史排查判断**：LCD RST 引脚在 P2.7（Port 2），与 FLPR VPR 管理有关，怀疑操作时序导致阻塞。具体底层机制未在本次排查中重新验证。

**解决方案**：
1. 将 `device_is_ready(mspi_dev)` 检查移到所有 Port 2 GPIO 操作之前。MSPI 设备就绪意味着 FLPR VPR 固件已加载运行，此后操作 Port 2 GPIO 才安全。
2. 当前实现先用 `gpio_pin_configure_dt(GPIO_OUTPUT_INACTIVE)` 释放复位，再用 `gpio_pin_set_dt(1)` 拉低、`gpio_pin_set_dt(0)` 拉高；低电平保持 100ms，释放后等待 120ms。

**正确的初始化顺序**：
```
固定 3.3V 供电 → MSPI 就绪检查 → RST 操作 (Port 2) → MSPI 设备配置 → 初始化序列 → PWM 背光
```

### 问题2：PWM 背光与 Port 2 GPIO 资源冲突

**现象**：
- `pwm_set(flags=1)` (PWM_POLARITY_INVERTED) 后，下一步的 Port 2 GPIO configure 卡死
- `pwm_set(pulse != period, flags=0)` (非 100% 占空比) 后，同样卡死
- 只有 `pwm_set(period, period, 0)` (100% 占空比) 不会卡死

**历史排查判断**：曾怀疑 PWM 启动与 Port 2/FLPR 操作之间存在资源或时序冲突。此前关于共享总线、GPIOTE/DPPI 的具体根因解释尚未确认，不作为已证实的硬件结论。

**解决方案**：
1. PWM 背光启动放在 gc9b72_init() 的最后一步——所有 Port 2 GPIO 操作完成之后
2. 当前 PWM 使用 flags=0，初始化亮度为 95%；保留既有顺序，避免恢复历史卡死行为
3. 提供 `gc9b72_set_brightness()` 动态调节接口，运行时稳定性仍需实机验证

### 问题3：Sleep Out 延时不足

**现象**：屏幕亮屏但可能显示异常。

**历史修复**：Sleep Out 命令 (0x11) 后等待从 20ms 增加至 120ms。该项是当前初始化时序的一部分，不能据此认定本次彩色纹路由延时不足造成。

**解决方案**：将 Sleep Out 后的延时从 20ms 改为 120ms。

### 问题4：QSPI 命令封装与 RAMWR 事务拆分

**Git diff 中的旧实现**：寄存器帧为 `02 CMD`，地址只有 1 字节；写像素先单独发送 `32 2C 00`，释放 CS 后再发送裸像素数据。

**当前修复**：寄存器帧改为 `02 00 CMD 00`；像素头部改为 `32 00 2C 00`，与像素合并发送，移除原来单独的 `00` 数据和裸数据事务。增加对齐暂存区及显式 RGB565 字节整理，纯色与 UI 共用传输函数。

这些改动是当前可显示版本的组成部分；本次没有逐项回退对比，不能把每项改动单独认定为实机故障根因。

### 问题5：64MHz 出现彩色纹路，8MHz、32MHz 验证可行

**实机现象（2026-10-10）**：背光正常，但屏幕出现肉眼可见、颜色各不相同的纹路，并非拍摄摩尔纹。逻辑分析仪截图中的 CLK 异常由采样率不足造成，不能作为没有时钟输出的证据。

**对比结果**：用户将实际显示频率从 64MHz 降至 8MHz 后反馈显示正常，并提供了边界清晰的多色水平条带照片。

**后续验证**：用户进一步确认 32MHz 已实机验证可行，与当前源码 `GC9B72_MSPI_FREQ_HZ=32000000U` 一致。

**结论范围**：当前版本在 8MHz 下已验证能正常显示测试图，32MHz 也已确认可行；原异常与高频通信可靠性相关。模组允许的时序、排线信号质量、主控输出时序等具体原因尚未区分。此结果不代表完整 LVGL UI、触摸或长期稳定性均已验证，也不代表 32MHz 是最高可用频率。

**频率记录**：

| 项目 | 配置或实机结果 |
| --- | --- |
| 64MHz | 本次原配置下出现彩色纹路 |
| 8MHz | 用户实机确认显示正常，作为排查基准 |
| 32MHz | 用户实机确认可行，当前源码 `GC9B72_MSPI_FREQ_HZ=32000000U` |
| 独立 sQSPI 测试 | `CONFIG_APP_SQSPI_TEST_FREQ=8000000`，不控制显示驱动 |
| 设备树 | `mspi-max-frequency=51MHz`；自定义驱动通过 `.freq` 配置频率，不应把设备树数值当作当前实机频率或已验证上限 |

当前使用已验证可行的 32MHz；8MHz 保留为排查基准。后续如需继续提升刷新速度，从 32MHz 逐档提高，测试纯色、图片、局部刷新和动态 UI，检查纹路、闪点及错行；最终频率需要留出稳定性余量。

---

## 四、关键约束备忘

| 约束 | 说明 |
|------|------|
| Port 2 GPIO 需 FLPR 就绪 | 操作 P2.x 引脚前必须确认 mspi_dev ready |
| PWM 与复位顺序 | 保持先完成 Port 2 复位操作、再启用 PWM 的历史规避顺序；底层冲突机制待确认 |
| sQSPI 数据缓冲区对齐 | data_buf 必须 32 位对齐 |
| sQSPI 保留内存 | 16KB (0x2007C000-0x2007FFFF)，实际可用 SRAM ~495KB |
| PWM flags | 当前使用 flags=0，保留历史规避配置 |
| Sleep Out 延时 | 当前 0x11 命令后等待 120ms |
| RGB565 线序 | 每像素 2 字节，高字节先发送；MSPI endian 配置不能替代像素格式整理 |
| RAMWR 事务 | 单线头部和四线像素数据必须在同一次 CS 有效期间发送 |
| 写屏线程 | `pixel_buf` 共用，fill 与 flush 需串行调用；fill 从 UI 线程调用 |
| 显示频率 | 实际配置来自 `GC9B72_MSPI_FREQ_HZ`；8MHz、32MHz 已实机验证可行，当前使用 32MHz，64MHz 曾异常 |
| 波形采集 | 采样率必须足够覆盖实际 SCK；高频欠采样截图不能证明 CLK 停止或用于可靠解码 |

---

## 五、当前状态与待验证

- 历史记录为代码可编译通过；本次仅更新文档，没有重新编译或烧录
- 已验证：背光正常；实际显示频率降至 8MHz 后测试图显示正常，肉眼彩色纹路问题消失
- 已验证：当前源码配置的 32MHz 已由用户确认实机可行；持续动态刷新及长期稳定性仍待验证，后续若出现异常可恢复 8MHz 基准排查
- 待验证：开机红/绿/蓝全屏填充的颜色顺序、完整 UI 的颜色与方向，以及局部刷新边界
- 待验证：触摸是否正常响应
- 待验证：LVGL GUI Guider 界面是否完整加载
- 待验证：提高频率后的动态刷新及长期稳定性，必要时用示波器检查屏幕端 SCK/DQ 的信号质量
- 排查资料：`DISPLAY_DEBUG.md` 包含事务字节、窗口示例及已同步的频率验证结果；实际接线参考 `LCD_PINOUT.md`
