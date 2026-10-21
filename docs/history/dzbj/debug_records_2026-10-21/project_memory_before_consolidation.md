# demo_dzbj 项目工作总结

更新日期：2026-10-15。依据当前工作区 Git diff、驱动代码及实机反馈整理。

**最新触摸结论（2026-10-15）**：用户已确认此前触点漂移由触摸芯片排线问题引起；随后更新程序后触摸完全不可用，用户怀疑固件不匹配，尚未确认。当前工作区已回到未包含固件更新入口的运行态驱动，实际触摸是否恢复待测试。此前坐标、协议及固件相关推测不能作为漂移根因，详细交接见第七节；下文旧状态为当时的阶段性记录。

## 一、项目概述

将 L_CT4IT02_1698W 工程中的 GC9B72 显示屏 + BL6178 触摸 + LVGL 8.3.9 移植到 Zephyr RTOS，运行在 nRF54LM20DK (nrf54lm20b/cpuapp) 开发板上。

- 主控：nRF54LM20B (Cortex-M33F, 128MHz, 511KB SRAM)
- 显示：GC9B72, 360x360, RGB565, sQSPI Quad 1-1-4；8MHz、32MHz 均已实机验证可行，当前源码配置为 32MHz
- 触摸：BL6178, I2C (0x2C)，当前 100kHz（原配置 400kHz）；轮询诊断版已读到有效触摸，最新仅中断版本待验证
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
- I2C22 配置（P1.14 SDA, P1.15 SCL，当前 100kHz 排查基准）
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
- `gc9b72_write_area()` 共用于 LVGL flush 和纯色填充，每块最多40行（2026-10-15从8行扩大），逐块设置CASET/RASET窗口；坐标终点包含在内，全屏为 `(0,0)-(359,359)`
- 使用独立的28800字节、4字节对齐的pixel_buf（原5760字节），按RGB565高字节在前整理数据，兼容源缓冲奇数像素偏移，不修改LVGL源缓冲；区域写入持有外层runtime PM引用，退出时释放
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
- 初始化检查设备就绪及 GPIO 配置结果，ID 通信最多尝试 3 次；全部失败返回错误，主程序不注册触摸输入设备。回调先注册，再启用物理下降沿中断
- 已参考原工程补齐 `0A F5 B8` 命令及 `0x00` 响应读取、触摸帧前置 `01 01` 写入。原先超时的硬件原因已确认为 VDD_EXT 未供电；芯片 ID 本身仍待确认
- 校验单点、事件及 360×360 坐标范围；DOWN/MOVE 上报按压，UP/NONE 上报释放；无效帧或传输失败取消残留按压，不将越界坐标钳位到屏幕边缘
- 可选 `CONFIG_APP_TOUCH_POLL_TEST` 提供串行轮询、计数及原始帧诊断，目前已关闭。完整排查过程见下文问题6～9及 `TOUCH_DEBUG.md`

### 2.4 主程序与构建配置

- `src/main.c` 当前试用路径：lv_init → gc9b72_init → 显示注册 → 同步开机图 → 触摸初始化/注册 → 等待开机图最小时长 → trial_ui_init表盘 → lv_task_handler主循环。纯色诊断当前关闭；关闭试用开关则走原应用setup_ui
- `prj.conf`：MSPI/GPIO/I2C/PWM/PM 配置，堆内存 280KB
- `CMakeLists.txt`：外挂 LVGL 8.3.9 源码 + GUI Guider 生成代码
- 新增 `gc9b72_fill(uint16_t rgb565)`；`CONFIG_APP_LCD_COLOR_TEST=y` 时，LVGL 注册前依次填充红 `0xF800`、绿 `0x07E0`、蓝 `0x001F`，各保持 1 秒，绕过 LVGL 绘制但复用底层写屏路径
- 当前 `CONFIG_APP_SQSPI_TEST=n`，运行显示应用；2026-10-15 已关闭开机纯色测试，改用现有Lierda图片启动页。`CONFIG_APP_SQSPI_TEST_FREQ=8000000` 仅影响独立 sQSPI 测试，不影响显示驱动频率
- 2026-10-14 按用户同意的前三阶段启用 `CONFIG_APP_LVGL_TRIAL=y`：独立首页、触摸验证页、亮度设置页，详见 `UI_TRIAL.md`。试用界面不编译原生成UI资源，改为 `n` 可恢复原应用

### 2.5 LVGL 三阶段试用界面（2026-10-14）

- `src/ui/trial_ui.c`：创建并复用三页，不使用切换动画；首页显示运行时间和输入可用状态，触摸页显示坐标、按压/释放计数、绿色触点及按钮点击数；设置页提供10%～100%亮度滑块及10/50/100%快捷按钮
- `bl6178_get_input_status()`：仅UI线程使用，读取实际送入LVGL的坐标/状态/累计次数；不直接从界面读取I2C或操作工作队列
- `gc9b72_set_brightness()` 由void改为返回错误码，成功后更新占空比缓存，`gc9b72_get_brightness()`返回最近成功值。界面写入失败回滚显示；数值不表示测得的光学亮度，不保存Flash，重启恢复95%
- 页面及PWM操作集中在UI线程，50ms定时器更新诊断显示，未改变输入读取周期；`CONFIG_APP_TOUCH_POLL_TEST=n`，仍需验证真实中断输入
- 试用版和关闭试用的原界面版本均已编译通过（后者使用独立临时构建目录，`build/` 保留试用版）；本机真实LVGL测试通过导航、点击计数、触点/状态、PWM失败回滚和预设、100次页面切换复用，并检查三页圆形渲染预览。尚未上板验证，验收步骤见 `UI_TRIAL.md`

---

### 2.6 开机固定图与手表首页（2026-10-15）

- 用户选择先用工程现有图片、手动设置日期时间。`APP_LCD_COLOR_TEST=n`，移除正常启动的红绿蓝填充；新增 `APP_BOOT_SPLASH_MS=2000`，设置0可跳过开机图
- `trial_ui_show_boot_image()`在显示注册后、触摸初始化前同步显示 `generated/images/_watch_360x360.c` 的Lierda标识图。触摸初始化后显示达到最小2秒再进入首页，随后释放开机页对象；若触摸耗时超过2秒则继续显示至初始化结束
- 首页替换为时:分、秒、年月日、星期，保留Touch/Light入口，新增Set time手动设置页。首次未设时间显示占位符；滚轮选择年/月/日/时/分，Apply校验后保存并将秒置00，Cancel不修改原时间
- `src/ui/watch_clock.c/.h`独立处理本地时间，以64位单调运行时钟走时，支持公历日期校验、跨日/跨年/闰年；没有RTC、网络校时或掉电保持，重启后需重新设置。编辑页默认2026-01-01 12:00只是表单建议，不作为已设置时间
- 本机真实LVGL测试通过开机图、表盘/时间设置、非法日期拒绝、秒与星期刷新、跨年/闰年及超过32位毫秒回绕时长，保留触摸和PWM回归检查；最终版本已用 `./build.sh` 全量编译通过，Flash约754KB、RAM约344KB。具体配置和上板验收见 `UI_TRIAL.md`，尚待上板

### 2.7 滚轮与页面切换卡顿优化（2026-10-15）

- 用户实机反馈点击、滚动和切页有明显长停顿；具体瓶颈尚待优化后实机耗时日志确认，不能只凭源码检查认定根因
- 同步写屏从8行扩大到40行，与LVGL绘制缓冲匹配；全屏从45块/135次窗口与像素传输降至9块/27次。区域写入期间增加外层runtime PM引用，使SDK每次传输内部get/put不再立即反复休眠唤醒；错误路径也释放引用
- LV_COLOR_16_SWAP=0时直接读取RGB565 full字段，仍按高字节在前输出。频率保持已验证的32MHz，没有启用SDK不支持的异步MSPI
- 关闭时间滚轮回弹与按钮过渡；增加超过100ms的Display refresh slow和LVGL handler slow日志，每2秒最多报告一次，便于区分写屏与UI处理耗时。指标范围详见DISPLAY_DEBUG.md
- 最新固件全量编译通过，RAM约367KB（暂存区增加约23KB）、Flash约755KB；本机UI/日期回归和显示驱动窗口/像素/PM错误路径测试通过。真实卡顿是否改善、较大块是否稳定仍需上板验证
- 用户另确认卡顿期间触摸命令写入返回-5/EIO。新增同一工作队列上的10ms延后重试、最多两次，暂保留按压状态；完整读取恢复打印Touch I2C recovered，连续失败或非EIO错误仍释放，避免无限重试。该措施不代表具体NACK原因已解决，需连同刷屏优化上板验证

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

### 问题6：BL6178 初始化超时，最终定位为 VDD_EXT 未供电

**过程**：最初完全无触摸，ID 读取返回 `-116`，旧代码却继续报告初始化成功。当前 Zephyr 中 `-116` 为 `-ETIMEDOUT`，不是芯片 ID 不匹配。降至 100kHz、复位释放后等待 200ms、读取重试 3 次仍失败；每次约 500ms，与 `CONFIG_I2C_NRFX_TRANSFER_TIMEOUT=500` 一致。

按参考驱动补齐命令后，分阶段日志确认第一笔 `0A F5 B8` 写入就超时，尚未进入响应读取。设备树中 I2C22 已启用，共用实例的 SPI22/UART22 均禁用。波形显示 SDA/SCL 大部分时间为低，RST 有高→低→高过程。

**用户确认的硬件原因**：VDD_EXT 未接 3.3V。原理图中的 SDA/SCL 各由 4.7kΩ 上拉到 VDD_EXT；补接后初始化通信完成，开始出现触摸数据。无需重复添加上拉，背光或 VCC 正常不能证明 VDD_EXT 已供电。

| FPC 引脚 | 信号 | 当前接法与要求 |
| --- | --- | --- |
| 1 | VCC | 3.3V |
| 2 | VDD_EXT | 必须接 3.3V；SDA/SCL 上拉电源 |
| 3 | IIC_SCL | P1.15 |
| 4 | IIC_SDA | P1.14 |
| 5 | TP_RST | P1.11，低有效，运行时为高 |
| 6 | TP_INT | P1.10，当前正常工作路径依赖下降沿中断 |
| 7、12、14、16 | GND | 与开发板共地 |

引脚图为 `image copy.png`；不要将 LCD_RST（8号）当成 TP_RST，或将 LCD_TE（13号）当成 TP_INT。

### 问题7：参考驱动存在两种 ID 读法，身份确认尚未完成

参考工程 Windows 路径：

```text
D:\WorkSpace\Lierda\SVN\branch\nRF54L\LM20B\doc\cat.1_prj\cat1.bis_opencpu_internal\examples\L_CT4IT02_1698W
```

WSL 对应 `/mnt/d/WorkSpace/Lierda/SVN/branch/nRF54L/LM20B/doc/cat.1_prj/cat1.bis_opencpu_internal/examples/L_CT4IT02_1698W`。示例 `driver/src/lvgl/lvgl.c` 注册 `g_liot_tp_bl6178`；实际驱动在 SDK 根目录 `components/driver/tp/bl6178/liot_tpDev_BL6178.c`，I2C API 文档在 `components/kernel/lierda_api/liot_i2c/liot_i2c.h`。

- 参考 `init()`：写 `0A F5 B8`，再通过 `0x00` 读取 ID；实机结果为 `00`，预期为 `23`。
- 参考 `get_ic_info()`：直接读取 `0xB8`。最新代码在命令式结果不匹配时做对照读取，打印 `ID comparison: command=... direct_B8=...`；仅直接读到 `23` 才采用该结果，尚未得到新版本实机反馈。
- 参考 `read_touch()`：先写 `01 01`，再从 `0x01` 读 8 字节；当前移植已补齐。
- slave 参数按参考 API 为 7 位/10 位地址，因此使用 7 位 `0x2C`，线上写/读地址字节为 `58`/`59`，不改成 `0x16`。
- 参考示例关闭固件自动更新；本次没有执行升级、擦除或改写触摸固件。
- 原平台底层 I2C 实现只找到静态库，STOP/repeated START 的行为未完全核对。当前 Zephyr 寄存器读取使用 repeated START；不要将 API 成功返回或能读坐标等同于芯片身份已确认。

### 问题8：空闲占位坐标导致 LVGL 持续越界报警

补接 VDD_EXT 后，未触摸时反复出现 X=16383（`3FFF`）、Y=4095（`0FFF`），恰为坐标掩码下的全 1 值。原代码只判断触点数非零，忽略事件及范围，导致无效坐标被保存为按压状态，LVGL 每次轮询都重复报警。

轮询日志确认空闲帧为 `01 FF FF FF FF FF FF FF`（个别帧存在 FE），其事件为 3，参考驱动映射为 NONE。松手时首字节仍可能是 01，因此不能仅依靠点数判断释放。

**当前处理**：0点释放；单点 DOWN=0、MOVE=2 且坐标在 0～359 才上报按压；UP=1、NONE=3 释放且不使用占位坐标；异常点数、越界及读取失败取消按压。释放标志使用原子操作，保留最后有效坐标的延迟释放逻辑。首帧和前3次无效帧有限次日志；2026-10-14 已将原来前5次有效坐标日志替换为持续的 DOWN/MOVE/UP 动作日志。

### 问题9：轮询诊断确认有效触摸，正常仅中断模式待验证

为区分中断与数据问题，曾开启 `CONFIG_APP_TOUCH_POLL_TEST=y`：每次读取结束等待 50ms 再读取，不依赖 INT；与中断工作共用系统工作队列串行执行，每2秒报告 INT 电平、irq/reads/errors/invalid/valid/releases 计数及最近成功帧。

用户实机日志的关键证据：

| 阶段 | 日志/原始帧 | 结论 |
| --- | --- | --- |
| 空闲 | `irq=0`，`01 FF FF FF FF FF FF FF` | NONE 占位数据，不作为按压 |
| 按下/保持 | `01 01 81 5C 00 69 FF FF` | MOVE，X=348、Y=105；另有有效 DOWN 日志 |
| 移动 | `01 01 80 AF 00 B9 FF FF` | MOVE，X=175、Y=185，坐标发生变化 |
| 松手 | `01 00 40 AC 00 B9 FF FF` | UP，最后坐标 X=172、Y=185 |
| 中断 | `irq` 从0增至264 | GPIO 中断回调已触发，报告时 `INT=1` 不代表没有脉冲 |
| 偶发错误 | 一次前置写入返回 `-5`，随后恢复 | 当前 Zephyr 为 EIO，TWIM 可将地址/数据 NACK 等错误转换为该值；具体原因未区分 |

轮询版证明数据与中断回调可工作，不能单独证明仅中断模式的完整 UI 交互已正常。已将轮询关闭，并加入 B8 直接 ID 对照读取，尚未获得该流程的烧录反馈。2026-10-14 进一步将动作日志统一为 `Touch DOWN/MOVE/UP`，替换旧的 `Valid touch` 和 `Touch released`。

### 2026-10-14：持续输出触摸动作日志

按用户要求，在 LVGL 输入回调最终状态处记录每次 `Touch DOWN: x=... y=...` 和 `Touch UP: x=... y=...`；按住期间坐标变化输出 `Touch MOVE: x=... y=...`，移动日志间隔至少100ms，静止保持不重复打印，无总次数限制。UP 使用最后有效坐标；这些日志反映驱动提交给 LVGL 的状态，因此 I2C 错误或无效帧取消按压也可能产生 UP，不把它当成原始芯片 UP 事件的独立证据。改动不改变触摸上报频率，轮询仍关闭，实机效果待验证。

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
| 触摸上拉电源 | SDA/SCL 已各有4.7kΩ上拉到 VDD_EXT；FPC 2号必须实际接3.3V |
| 触摸地址与中断 | I2C 7位地址2C；P1.10使用物理下降沿，回调先注册再使能 |
| 触摸状态 | 不能只看点数；UP/NONE忽略占位坐标，DOWN/MOVE校验范围 |
| 触摸诊断 | 轮询仅用于排查，目前关闭；I2C有波形不代表有有效坐标，日志限额耗尽不代表无中断 |

---

## 五、当前状态与待验证

- 最新触摸排查修改已运行 `./build.sh` 编译通过；尚未烧录验证
- 已验证：背光正常；实际显示频率降至 8MHz 后测试图显示正常，肉眼彩色纹路问题消失
- 已验证：当前源码配置的 32MHz 已由用户确认实机可行；持续动态刷新及长期稳定性仍待验证，后续若出现异常可恢复 8MHz 基准排查
- 待验证：开机红/绿/蓝全屏填充的颜色顺序、完整 UI 的颜色与方向，以及局部刷新边界
- 已定位此前触摸初始化超时的硬件原因：用户确认 VDD_EXT 未接 3.3V，补接后初始化不再失败；原理图显示 SDA/SCL 各由 4.7kΩ 上拉至 VDD_EXT
- 已验证：启用轮询诊断后，触摸中断计数增至 264，有效 DOWN/MOVE 坐标随移动变化，松手出现 UP 帧；坐标过滤后未再报告 LVGL 越界。未触摸帧包含 FF 占位坐标及事件 3（参考驱动为 NONE），现按无有效触点处理
- 当前待验证：最新已关闭 `CONFIG_APP_TOUCH_POLL_TEST`，验证仅靠中断的按下、移动、松手；保留可选轮询诊断和按压→释放日志。实机有一次写入 `-5`（EIO）后恢复，需持续观察稳定性
- 芯片 ID 尚待确认：参考初始化命令流程实机读到 00；参考 `get_ic_info()` 另有直接读 B8 的方式，现已补充对照读取，只有读到预期 23 才判定匹配，最新对照读取待上板
- 待验证：LVGL GUI Guider 界面是否完整加载
- 待验证：提高频率后的动态刷新及长期稳定性，必要时用示波器检查屏幕端 SCK/DQ 的信号质量
- 排查资料：`DISPLAY_DEBUG.md` 包含事务字节、窗口示例及已同步的频率验证结果；实际接线参考 `LCD_PINOUT.md`

## 六、下次继续触摸调试的入口

1. 保持显示32MHz、触摸100kHz和当前复位时序，先确认 VDD_EXT 供电，避免同时修改多个已可工作的条件。
2. 运行 `./build.sh`，按已有流程烧录 `build/zephyr/zephyr.hex`；当前 `CONFIG_APP_TOUCH_POLL_TEST=n`，启动后不应出现周期轮询统计。
3. 记录 `ID comparison`、最终 `chip_id`、首个原始帧；确认直接B8是否读到23。两种结果都不匹配时继续核对读协议/实际芯片身份，不屏蔽警告代替验证。
4. 验证不触摸、点击、保持、移动、松手，以及 UI 点击/滑动行为；观察 `Touch DOWN`、`Touch MOVE`、`Touch UP`，确认松手后没有残留按压。动作日志没有前5次限制，移动限频100ms，静止保持不重复打印。
5. 如仅中断模式失败，临时重新开启 `CONFIG_APP_TOUCH_POLL_TEST=y` 并重编译；同时抓 SDA=P1.14、SCL=P1.15、RST=P1.11、INT=P1.10，100kHz 下可用10MS/s采样，结合 ACK 与中断计数判断。
6. 持续操作观察 `-5` 是否重现；若频繁出现，抓失败时刻的地址/数据 ACK，并检查电源、排线和信号质量，尚不将单次恢复视作长期稳定性通过。

修改文件：`src/touch/bl6178.c`、`Kconfig`、`prj.conf`、`boards/nrf54lm20dk_nrf54lm20b_cpuapp.overlay`；补充资料为 `TOUCH_DEBUG.md`。显示修复提交为 `94621f9`；本轮触摸驱动与调试记录一并提交，最新仅中断模式与 ID 对照读取的实机验证仍待完成。

## 七、触点漂移结论及更新后故障交接（2026-10-15）

- **用户已确认**：此前触点漂移、按压位置与出点位置明显不一致，是触摸芯片排线问题引起。不要继续将此前的上半屏偏移作为交换轴、减256、坐标缩放或软件校准的依据。
- **独立的后续故障**：加入参考工程触摸固件更新流程并烧录新程序后，触摸完全不可用。用户认为可能是固件不匹配；这仍是待验证假设，不能写成已确认根因，也不能仅凭此断定芯片损坏。
- **此前升级实机证据**：下载模式芯片ID读取为0x23；固件写入后的读回校验连续在0x022B失败，返回-EILSEQ（-138），触摸初始化被中止。后续恢复程序读到版本/参数和标记全0，芯片校验未就绪或超时（-116），未完成恢复。这些现象尚未区分固件/面板参数不匹配、读响应问题或芯片内镜像状态异常。
- **参考文件范围**：参考示例明确选择GC9B72显示驱动和BL6178触摸驱动。参考触摸固件位于 `components/driver/tp/bl6178/bl_fw.h`，数组 `fwbin[]`，长度0x7B8C（31628字节）；同一显示芯片型号不能证明随附触摸固件适配本块面板。
- **回退状态**：用户已要求退回更新前的程序作对比。记录本次交接时，工作区干净，`prj.conf` 为 `CONFIG_APP_LVGL_TRIAL=y`、`CONFIG_APP_TOUCH_POLL_TEST=n`；当前源码不含此前新增的BL6178固件同步入口及相关文件。回退MCU程序不会还原已经改写的触摸芯片Flash，尚未获得回退后触摸恢复的实机确认。
- **下次继续时**：先确认排线连接可靠，记录当前运行程序与芯片状态；如仍无响应，收集回退版完整初始化及按下/移动/松手日志。再次加载触摸固件前应核对实际触摸IC、面板型号及对应固件/参数，不因GC9B72显示型号相同就再次启用自动更新。
- 用户当前要求先保存以上结论，随后转入下一项工作；本次仅更新项目记录，未修改驱动或执行升级。

## 八、OpenSDK工作区迁入（2026-10-15）

- 当前工程路径：`/home/rogen/zephyrproject/open_sdk/examples/dzbj_demo`。原`/home/rogen/zephyrproject/dzbj_demo`已整体迁入，包含`.git`及未提交的架构文档，Git历史保留。
- 本阶段只迁移工程和适配构建路径；`src/`、`lvgl/`、`generated/`、`watch_earth_2015/`暂保留原布局，未改变显示、触摸和UI实现。公共API、驱动和应用的分层拆分仍按`docs/OPENSDK_FRAMEWORK.md`后续实施。
- 构建入口：新工程目录执行`./build.sh`，或从任意目录使用脚本绝对路径。脚本根据自身位置定位工程，显式指定west源目录和输出目录，并在选定的NCS工作区内调用west。
- 默认NCS仍为`/home/rogen/ncs/v3.4.0`，工具链仍为`/home/rogen/ncs/toolchains/fbf7391cab`，Python环境仍为`/home/rogen/zephyrproject/.venv`。以后优先使用`open_sdk/component/basePkg/ncs/<版本>/`及`open_sdk/tools/toolchain/<标识>/`下完整安装；也可通过`NCS_BASE`、`TOOLCHAIN_BASE`、`VENV_DIR`覆盖。本次未复制或更新NCS和工具链。
- 新产物：`open_sdk/gccout/dzbj_demo/v3.4.0/build/zephyr/zephyr.hex`（同目录含ELF/BIN）。后续烧录使用此位置，替代前文历史记录中的项目内`build/zephyr/zephyr.hex`。完整构建日志位于`open_sdk/gccout/dzbj_demo/v3.4.0/build.log`。
- 旧构建缓存归档至`open_sdk/gccout/dzbj_demo/pre_migration_build/`，包含旧绝对路径，仅供对照，不用于迁移后的编译或烧录。
- 迁入后默认LVGL配置已完成pristine编译：目标`nrf54lm20dk/nrf54lm20b/cpuapp`，FLASH 755072字节（36.22%），RAM 367096字节（70.16%）。尚未烧录，显示和触摸的实机状态不因编译通过而视为已验证。
- 构建说明、编辑器workspace和架构文档已同步路径；本次未提交Git。

## 九、统一Git仓库根目录（2026-10-15）

- Git仓库根目录调整为`/home/rogen/zephyrproject/open_sdk`，主分支保持`master`；各组件与`examples/dzbj_demo`在同一仓库维护，不使用子仓库或submodule。
- 原`.git`从`examples/dzbj_demo/`移至工作区根目录。原master的11条提交及其他引用可达历史保留，未改写提交号；迁移前HEAD为`8a62a87767257f118c70a5d73e1312a00239ccd8`。历史提交中的路径仍反映当时布局，后续通过目录迁移衔接。
- 索引中的487个原跟踪文件统一加上`examples/dzbj_demo/`前缀，原未提交修改和`dzbj_demo.code-workspace`的删除状态保留。目录迁移及根级说明/占位文件已暂存，尚未创建迁移提交。
- 根`.gitignore`排除`gccout/`、构建缓存、本机NCS源码及工具链安装；空目录使用`.gitkeep`保留。NCS升级基线仍需按架构方案后续落实冻结manifest。
- 日常在`open_sdk`根目录执行Git操作；编译入口仍为`./examples/dzbj_demo/build.sh`，本次只调整Git元数据和文档，没有改变应用源码或重跑编译。

## 十、OpenSDK迁移基线提交（2026-10-16）

- 用户授权提交当前OpenSDK工作区，包含统一仓库根目录、工程迁入、构建脚本适配、架构说明和目录占位文件。
- 保留原提交历史；现有`dzbj_demo.code-workspace`删除状态一并提交。第八、九节中的“未提交”描述为当时状态，本次提交形成新的迁移基线。
- 构建沿用迁入时已通过的NCS 3.4.0 pristine结果，本轮仅更新交接文字并提交，不重复编译，未烧录硬件。

## 十一、首轮组件归位与构建验证（2026-10-16）

- 外部`/home/rogen/zephyrproject/dzbj_demo`保留为对照备份，本轮只修改OpenSDK内代码。
- 驱动移至`component/driver`，外挂LVGL移至`component/thirdparty/lvgl`，时钟实现/接口移至`component/kernel/opensdk_api/src/watch_clock.c`及`inc/opensdk/watch_clock.h`；UI、生成资源和sQSPI测试进入框架对应目录。
- 唯一Zephyr入口为`component/kernel/core/main.c`，产品与demo各提供一份编译时选中的`user_main`；旧`src/`不再存在于构建清单。
- LVGL回调/注册移到项目`driver/src/lvgl`，驱动头文件不再依赖LVGL。显示初始化表、触摸I/O及解码路径和438个LVGL/资源文件与备份比对一致，32MHz及I²C重试策略不变，没有启用器件固件升级。
- 根Makefile提供`make build`、`make sqspi`、`make test`；底层使用CMake/Kconfig。构建脚本新增`--`后CMake参数转发，NCS和工具链仍引用外部安装。
- 默认应用pristine通过：Flash 756844字节、RAM 367096字节；sQSPI模式pristine通过：Flash 69472字节、RAM 307760字节。分别输出`gccout/dzbj_demo/v3.4.0/build/zephyr/zephyr.hex`和`sqspi/zephyr/zephyr.hex`。
- 现有显示/UI主机回归通过，显示测试新增交换字节输入验证。尚未上板，触摸硬件/固件恢复仍待实机确认。
- SDK统一公共API、状态管理和独立Zephyr HAL尚未全部实现；实际改动边界、文件位置和验证详情见根`docs/COMPONENT_MIGRATION.md`。未提交Git。

## 十二、烧录脚本段错误排查（2026-10-17）

- 用户执行download.sh时在“using runner nrfutil”后遇到Segmentation fault，旧参数skip-rebuild同时提示弃用。弃用提示不等于段错误根因。
- 改用`--no-rebuild`；显式以项目虚拟环境Python运行west，SDK site-packages作为后置依赖回退，不再通过PATH/PYTHONPATH覆盖虚拟环境解释器及包。启用Python faulthandler，便于再次崩溃时输出调用栈。
- 新增`./download.sh --diagnose`：读取runner配置、查询工具版本及枚举调试器，不烧录、不擦除、不复位。
- 本次只读检查中nrfutil及runner创建、HEX读取正常，未复现原段错误；设备枚举为空。尚不能确认实际崩溃根因，也未执行实际烧录验证。若仍失败，收集诊断输出及faulthandler调用栈。

## 十三、open_sdk分支开发基线（2026-10-17）

- 用户要求将当前工作区提交到`open_sdk`分支；提交前已位于该分支，master保留原仓库迁移基线。
- 本次提交包含首轮组件归位、CMake/Kconfig与Makefile接入、LVGL适配拆分、设计/迁移文档及download.sh烧录和诊断脚本。工作区已有的nrf54LM20B示例目录及toolchain占位文件一并纳入。
- 编译/主机回归沿用本轮已完成的验证结果，提交前检查脚本语法、差异空白及依赖/产物排除规则；未执行烧录、未推送远程。烧录段错误的实际根因和硬件验证仍待确认。

## 十四、按硬件型号归档工程（2026-10-17）

- 用户reset上轮提交后，要求将dzbj_demo放到nrf54LM20B硬件目录。本轮将`examples/dzbj_demo`整体移动为`examples/nrf54LM20B/dzbj_demo`，保留工作区已有组件拆分和烧录脚本调整。
- 同步修正项目CMake、Kconfig、build.sh/download.sh、主机测试脚本的仓库根目录相对层级；根Makefile及当前架构/使用说明同步新位置。
- 构建产物继续位于`gccout/dzbj_demo/v3.4.0/build`和`sqspi`，不改变烧录镜像的默认输出路径。需要重新pristine构建，以替换旧源码目录的缓存引用。
- 外部`/home/rogen/zephyrproject/dzbj_demo`对照备份、同级board_doc及demo_lcd/demo_pwm/demo_tp目录保持原样。当前仍在open_sdk分支，本次不自动提交、不烧录。
- 新硬件目录下的默认应用与sQSPI模式均已pristine编译通过，Flash/RAM分别保持756844/367096字节和69472/307760字节。显示/UI主机回归通过；download.sh从其他目录执行dry-run正常。编译清单确认不再包含旧examples/dzbj_demo路径。

## 十五、工程更名为demo_dzbj（2026-10-17）

- 按用户要求，将`examples/nrf54LM20B/dzbj_demo`改名为`examples/nrf54LM20B/demo_dzbj`，CMake项目名、Kconfig标题、启动日志及根Makefile入口同步更名。
- build.sh/download.sh默认产物改为`gccout/demo_dzbj/v3.4.0/build`与`sqspi`；临时编译缓存及主机测试临时目录前缀同步新名称。旧gccout/dzbj_demo历史产物保留，不再作为默认烧录来源。
- 文档入口与当前路径同步更新；较早交接记录保留当时路径，外部`/home/rogen/zephyrproject/dzbj_demo`对照备份保持原名，不受本次更名影响。
- 本次只调整名称和路径，不改变驱动协议和界面逻辑，未提交Git、未烧录。

## 十六、更名版本验证与提交（2026-10-17）

- 用户确认当前`examples/nrf54LM20B/demo_dzbj`版本已验证编译和烧录成功，要求提交到`open_sdk`分支。此验证结论不扩展为所有触摸功能均已恢复。
- 提交范围为此前reset后保留的组件归位、构建/烧录脚本与文档，以及按nrf54LM20B归档并更名demo_dzbj的最终布局；产物目录为`gccout/demo_dzbj`。
- 本轮使用用户确认的编译/烧录结果，不重复构建或烧录；提交前检查分支、脚本语法、差异空白和构建产物排除规则。仅本地提交，不推送远程；master保持原迁移基线。

## 十七、硬件资料与demo目录整理（2026-10-17）

- 当前工程路径为`examples/nrf54LM20B/demo/demo_dzbj`，其余demo也统一放入硬件目录的`demo/`下。用户已完成目录移动，本次同步Makefile、CMake/Kconfig、构建/烧录脚本和主机测试的相对层级。
- 纳入用户新增的nRF54LM20 DK 0.7.0硬件设计资料及v1.0.2硬件用户指南，保留设计包内许可文件。构建产物仍输出至`gccout/demo_dzbj`。
- 本次提交到open_sdk分支，仅本地提交，不推送远程；旧章节路径为对应阶段的历史记录。
- 提交前验证：新路径下显示/UI主机测试通过，独立输出目录layout_config_check中的CMake/Kconfig配置生成通过，脚本语法和文档链接检查通过。本轮未重编译固件、未烧录。

## 十八、独立LCD刷屏测速例程（2026-10-17）

- 新增`examples/nrf54LM20B/demo/demo_lcd`独立Zephyr应用，复用GC9B72驱动及已验证的显示接线，不链接LVGL和触摸驱动。
- 默认32MHz，每项预热3次、计时120次；覆盖纯色全屏填充、全屏RGB565缓冲传输、中心120×120局部刷新。输出平均/最小/最大微秒耗时、API完成速率、循环实际速率和有效像素KiB/s；不将其称为面板扫描帧率，失败立即中止。
- `make lcd`或例程内`./build.sh`编译，`./download.sh`烧录，产物位于`gccout/demo_lcd/v3.4.0/build/zephyr`。共享脚本增加可选APP_SOURCE_DIR以复用环境设置；原demo_dzbj默认行为不变。驱动增加可配置频率及配置值查询，缺省仍为32MHz。
- 独立例程pristine编译通过：Flash 69648字节，RAM 306776字节；测速统计主机测试、已有显示回归、原手表工程CMake/Kconfig配置检查和烧录dry-run均通过。未实际烧录、未获取实机速率、未提交Git。详情见同级demo_lcd/doc/demo_lcd.md。

## 十九、demo_lcd默认30FPS动画（2026-10-17）

- 按用户要求在demo_lcd加入网格背景上的黄色弹跳小球，水平4秒、垂直3秒，12秒循环。默认CONFIG_LCD_DEMO_ANIMATION=y、CONFIG_LCD_ANIMATION_FPS=30，复用已有全屏RGB565缓冲，不新增第二张全屏缓存。
- 使用绝对帧时间表，将33.333毫秒周期分布为33333/33334微秒；绘制和同步全屏传输占用预算，仅等待剩余时间。过期时间槽跳过，位置按真实经过时间计算。每2秒报告实际完成帧率、平均工作耗时、超时和跳帧，不声称实机一定达到30FPS。
- make lcd构建默认动画；make lcd-bench保留原测速模式，并输出到独立benchmark目录。两个模式已pristine编译通过；动画Flash 69432字节、RAM 306776字节。
- 主机测试覆盖基准统计及动画调度，验证10秒30FPS计划无周期累积偏差、50毫秒传输时如实报告20FPS并跳帧、背景恢复、边界和失败停止。未实际烧录，目标硬件的实际帧率待验证，未提交Git。

## 二十、LCD例程开发基线提交（2026-10-17）

- 用户授权将独立LCD例程提交到open_sdk分支，包含刷屏测速、默认小球动画、可配置目标帧率、构建烧录入口及相关测试和说明。
- CONFIG_LCD_ANIMATION_FPS在prj.conf配置，范围1～60、默认30；播放时间表及跳帧计算均使用此值，支持构建参数临时覆盖。修改后需重新编译和烧录。
- 动画与测速模式已编译通过，测速/动画统计及调度主机测试通过；原显示回归及手表项目配置检查通过。实际LCD播放帧率尚未上板验证，不把目标30FPS作为实测速率。
- 本次仅本地提交，不推送远程；构建产物、NCS源码和工具链不纳入Git。

## 二十一、局部刷新与120次写入/秒目标（2026-10-17）

- 用户授权将小球改为局部刷新，并以120次写入/秒为目标。默认CONFIG_LCD_ANIMATION_FPS=120（范围1～120）、CONFIG_LCD_ANIMATION_PARTIAL=y；可关闭局部模式并设30FPS对比全屏传输。
- 启动完整写入背景和初始小球一次，不计入播放统计。之后恢复旧球、画新球，仅传输两位置的联合包围矩形，裁剪到屏幕范围；出现较大跳帧时矩形自动扩大，不残留旧球。
- 驱动新增gc9b72_write_area_strided接口，通过源行跨度360正确读取画布局部区域；复用已有40行暂存区，无新增像素缓存，连续写入API保持兼容。日志新增avg_bytes确认实际数据量。
- 默认固件pristine编译通过：Flash 69800字节，RAM 306776字节；局部/全屏调度、模拟面板画面重建、跨40行的行跨度数据、RGB565字节序及错误路径测试通过。真实硬件120次写入/秒尚待烧录日志确认，不等同面板120Hz。未提交Git。


## 二十二、连续全屏图像刷新率测试（2026-10-20）

- 用户要求测量接近逐帧视频送显的负载，新增 CONFIG_LCD_VIDEO_BENCH。当前 prj.conf 默认 y，优先于小球动画；关闭后恢复原模式。用户已有的动画 60 FPS、全屏刷新（PARTIAL=n）配置保留。
- 每帧重新生成多色 RGB565 纹理与移动圆形，完整传输 360×360×2=259200 字节，使用像素数组写接口，不使用纯色填充、局部更新、限帧或跳帧；复用已有单帧缓存。重复轮之间不主动停顿，仅打印统计。
- 预热与统计帧数沿用 LCD_BENCH_WARMUP_FRAMES / LCD_BENCH_FRAMES。分别报告图像生成、同步传输、整帧耗时及 tx_fps/e2e_fps；失败立即停止，不输出失败窗口的成功 FPS。串口报告和预热不计入统计窗口。
- 这是未压缩视频的全屏送显负载，不含视频文件读取、JPEG/H.264 解码或网络取帧；不代表面板扫描 Hz。实际视频解码播放能力需要加入真实解码/取帧路径后另测。
- 默认视频测试固件已编译通过：Flash 69900 字节，RAM 306776 字节（未增加全屏缓存）。主机回归通过，新增测试验证模式优先级、逐帧变化且多色的完整像素帧、生成/传输计时分离、预热排除、跨32位计数和错误中止。未烧录、未获得硬件实测 FPS、未提交 Git。
- make lcd-bench 显式关闭 VIDEO_BENCH 和 DEMO_ANIMATION，保留原静态对比测试。使用说明见 examples/nrf54LM20B/demo/lcd/doc/demo_lcd.md。

- 同日按用户视觉反馈，将高对比纹理改为蓝绿/灰紫平滑渐变：周期 smoothstep 插值，512 帧循环，取消反色及亮白轮廓。继续每帧传完整 259200 字节，统计逻辑不变。空间与循环边界连续性测试及目标编译通过，Flash 69916 字节、RAM 306776 字节；未烧录、未提交 Git。
- 同日添加屏幕顶部 `FPS xx.xx`：启动先显示占位符，测量阶段约每秒以成功帧数/实际耗时更新，轮末更新为该轮 e2e_fps 并在后续帧显示；排除预热和轮间报告。包含生成、文字绘制、传输和循环开销，不代表面板扫描 Hz。轻量点阵字直接写现有帧缓冲，无额外刷屏或全屏缓存。主机计时/标签更新回归及增量编译通过，Flash 70448 字节、RAM 306776 字节；未烧录、未提交 Git。
- 同日按用户要求测当前 sQSPI 极限，新增 `CONFIG_LCD_VIDEO_TX_ONLY`，当前 prj.conf 开启。每轮计时前准备固定渐变像素和上轮 FPS，窗口内只连续同步全屏发送，不重新生成、绘字、限帧或打印；屏幕 FPS 下一轮显示本轮 e2e_fps，首轮为占位符。仍测当前驱动打包/分块/命令开销，并非裸总线或面板扫描率。保持 32 MHz 不自动超频；关闭该宏恢复原渐变测试。主机测试覆盖固定像素反复完整发送、零生成时间、计时分离及错误退出。
  目标编译通过，确认 VIDEO_BENCH/TX_ONLY 均为 y，Flash 70220 字节、RAM 306776 字节；未烧录、未提交 Git。

## 二十三、sQSPI 64 MHz 软件配置补齐（2026-10-20）

- 用户反馈改为 64 MHz 后时钟异常、传输失败；此前 32 MHz 已实测可用。查阅 Nordic 官方 nRF54L sQSPI 移植说明，64 MHz 配置为 E0E1、GPIOHSPADCTRL.BIAS=0x6、sample_delay_cyc=0。官方链接及烧录验证步骤已写入独立 LCD 的 doc/demo_lcd.md。
- 本机 nrfxlib 使用 sQSPI v1.2.1，nrf/drivers/mspi/mspi_sqspi.c 固定 sample_delay_cyc=1 且未设置 BIAS。现有 P2 引脚已设 E0E1、SDK 已配置 FLPR PLL 128 MHz；因此发现的是高速软件配置缺口，尚不能认定已解释全部硬件异常。
- LCD Kconfig 放宽至 64 MHz，32 MHz 以上只允许 64000000。独立 lcd 例程改为请求 64 MHz，专属 overlay 声明同步更新；dzbj 手表应用仍默认 32 MHz。
- gc9b72 在高速配置下以 8 MHz 发送初始化/窗口寄存器，以 64 MHz 发送整个 RAMWR 像素事务（其单线头也为 64 MHz）。32 MHz 及以下保持原命令/像素同频。
- 新增 component/driver/lcd/src/nrf_sqspi_64mhz.c，使用链接包装在 MSPI 调用公开 nrfx 配置 API 前补齐 BIAS 和采样延迟；不改安装目录下的 NCS，不访问 MSPI 私有结构，沿用 SDK 锁和 PM。每次高速配置重设 BIAS，低速配置透传。仅在安全域 nRF54L/sQSPI 且请求大于 32 MHz 时编入；升级 NCS 要复核包装是否仍必要。
- 启动应打印 Bus clocks: commands=8000000 Hz, pixels=64000000 Hz；首次高速配置成功后打印 SCK=64000000 Hz sample_delay=0 BIAS=0x6。日志仅证明配置路径，硬件 SCK 应用足够带宽和采样率的仪器确认，64 MHz 周期约 15.625 ns。
- 主机测试通过：32/64 MHz 命令/像素频率选择、数据打包、PM 平衡和失败返回；高速适配测试验证低速透传、64 MHz 参数、副本不污染原配置、模拟 PM 后重设 BIAS及错误传播。LCD 渐变/纯传输测速回归通过。未烧录，64 MHz 实机效果待用户确认，不将编译成功当作传输验证。
- 64 MHz 默认测试固件目标编译通过：Flash 70540 字节、RAM 306776 字节。最终 ELF 反汇编确认 api_transceive 实际调用 __wrap_nrf_sqspi_dev_cfg，确认四数据线头文件配置和最终 .config 的 64000000/TX_ONLY=y。产物 gccout/demo_lcd/v3.4.0/build/zephyr/zephyr.hex；未提交 Git。

## 二十四、小球界面显示实测 FPS（2026-10-20）

- 在用户已切换的 VIDEO_BENCH=n 小球模式下增加屏幕 FPS，约每 2 秒更新，与串口 actual 同源，首次为占位符。关闭无效的依赖项 VIDEO_TX_ONLY；不主动更改用户的目标帧率、局部刷新和总线配置（用户在开发期间已将目标改为 120 FPS、PARTIAL=y，仍为 64 MHz）。
- 提取 lcd_fps_overlay.h 供小球和视频测速共用；固定文字背景清除旧字符，位于球运动区域上方。局部刷新只在数字更新时扩大该帧矩形，不增加写屏次数，无额外全屏缓存。测速包含文字绘制及扩大区域传输开销。
- 主机测试覆盖 120/30 FPS 局部、30 FPS 全屏、模拟面板画面重建和错误路径；慢速传输场景逐像素确认屏幕显示实际 20.00 FPS，独立于目标值；渐变及纯传输测试回归通过。
- 用户最新 120 FPS/局部刷新/64 MHz 配置编译通过，Flash 70688 字节、RAM 306776 字节；无新增全屏缓存。未烧录、未提交 Git。

## 二十五、64 MHz 配置合并至 GC9B72 初始化（2026-10-20）

- 按用户要求将独立 nrf_sqspi_64mhz.c 合并到 gc9b72.c 并删除原文件，CMake 只编译一个 LCD 驱动源文件。64 MHz 配置下才包含 nrfx 依赖、四线结构定义和链接包装；32 MHz 及以下不编入高速代码。
- gc9b72_init() 开始时复位高速使能状态，总线配置成功后设置 BIAS=0x6 并开启高速路径。初始化日志更新为 sQSPI 64 MHz enabled: sample_delay=0 BIAS=0x6；总线初始化失败不会开启高速模式。
- 保留同文件内公开 nrfx API 的传输配置适配：SDK 会逐事务重写 sample_delay=1，不能只在初始化设置一次。适配在原 MSPI 锁及 PM 恢复后应用 delay=0 并重设 BIAS；未初始化时拒绝高速请求，低速透传，不修改 SDK 或私有数据。
- 主机回归通过：32/64 MHz 像素打包、频率切换、PM 平衡；高速测试改为调用真正的 gc9b72_init()，检查初始化前拒绝、总线失败不使能、成功开启和 PM 后重设高速参数，以及错误传播。
- 合并后 64 MHz 目标构建通过：Flash 70516 字节、RAM 306776 字节。最终 ELF 仍确认 MSPI 进入同文件适配入口，构建中不再包含 nrf_sqspi_64mhz.c；未烧录、未提交 Git。

## 二十六、LCD 驱动按器件整理目录（2026-10-20）

- 按用户指定名称创建 component/driver/lcd/gc9B72/，直接存放 gc9b72.c、gc9b72.h；删除空的 inc/、src/ 目录，与 tp/bl6178/ 按器件组织的方式一致。前一项合并至初始化的 64 MHz 逻辑保留在新的 gc9b72.c 内。
- LCD CMake 更新源文件路径、头文件路径及 64 MHz 编译属性；显示驱动、LCD 测速及 trial_ui 的主机测试包含路径同步更新，原 include "gc9b72.h" 不变。迁移设计、框架目录及 LCD 说明文档同步更新；历史记录中的旧路径仅用于追溯。
- 显示驱动 32/64 MHz、高速初始化、LCD 全屏/局部刷新和测速、手表 UI 主机回归通过。
- 新目录下的 64 MHz LCD 目标编译通过，Flash 70516 字节、RAM 306776 字节，与移动前一致；未烧录、未提交 Git。

## 二十七、统一 LCD 设备操作表与公共 API（2026-10-20）

- 用户明确要求参考 Cat.1 工程公共头、器件操作表和 `LIOT_ADD_DISPLAY` 调用模式，已实现完整调用链，替代前两节仅整理文件的形式。当前结构以 docs/LCD_DEVICE_API.md 为准；Cat.1 参考目录为 /mnt/d/WorkSpace/Lierda/SVN/branch/CAT1/cat.1_prj/cat1.bis_opencpu_internal。
- 公共 API：component/kernel/lierda_api/liot_lcd/liot_lcd.h/.c；定义 liot_hal_lcdDev_t（func/info）、配置和 opaque 句柄，提供 init/init_ex、写区域、填色、行跨度/字节交换、亮度、信息、显示开关/睡眠和可选 refresh。0/负 errno 返回；配置复制、设备对象静态生命周期。当前单实例、同步 QSPI/RGB565/0°，不宣称已实现其他总线或旋转。
- 器件层：component/driver/lcd/inc/liot_lcdDev.h 为公共传输契约；src/liot_lcdDev_GC9B72.c 仅保留原初始化表、窗口、40 行打包和像素协议，导出 const liot_gc9b72_dev。旧 gc9B72/gc9b72.c/.h 已删除，型号操作为 static，不再向应用公开 gc9b72_* 接口。
- 后端：component/kernel/port/zephyr/liot_lcd_port.c 负责 MSPI/GPIO/PWM、锁、PM 和 64MHz 初始化/逐事务修正。没有独立高速启动文件，未修改 NCS。一次公共写屏调用持有锁及 PM 引用，错误也会恢复模式并释放引用；RAMWR 头和像素仍同 CS。
- 调用端：examples/nrf54LM20B/common/lcd_board.c 使用 LIOT_ADD_DISPLAY(liot_gc9b72_dev) 并通过 cfg.lcdDev 选设备，设置速率、复位时长及初始亮度，供手表和独立 LCD 例程共享。宏仅 extern，不自动编译/注册。现有刷图、动画、FPS、LVGL flush、亮度均改用公共 API；LVGL 注册入口改为 sdk_lvgl_display_register，读取设备信息中的尺寸。
- 现有 DK 的 sqspi/lcd-rst/pwm21 设备树连接保留，未切换至 LSD_SIP 原理图。BL6178 仅移除对旧 LCD 头文件的尺寸依赖，保持原有 360×360 边界、协议和固件策略。
- 主机回归：真实公共 API + GC9B72 + Zephyr 后端替身验证 32/64MHz、线上打包、行跨度/交换、PM/错误；两个设备表验证选择与分发、配置复制、句柄/边界、可选操作、亮度失败和初始化回滚；动画/测速/FPS、LVGL UI 回归通过。公共头 C++17 语法检查通过，初始化序列文本与迁移前完全相同。
- 独立 LCD（64MHz）编译通过：Flash 70928 字节、RAM 306824 字节（较前版多 48 字节，无新增全屏缓存）。手表工程（32MHz）编译通过：Flash 757492 字节、RAM 367144 字节；旧构建缓存指向 demo_dzbj，首次使用 -p always 重建，随后增量构建通过。最终 ELF 确认 liot_gc9b72_dev 为导出只读设备对象。
- 新接口是源码风格参考，不兼容 Cat.1 libliot_lcd.a 的二进制 ABI。详细使用、限制、新屏扩展和验证指令见 docs/LCD_DEVICE_API.md。尚未烧录验证、未提交 Git。

## 二十八、应用独立选择 LCD（2026-10-20）

- 按用户要求取消 examples/nrf54LM20B/common 中的共享 LCD 配置。手表设备选择和初始化移至 app/src/lcd_board.c，头文件移至 app/inc/lcd_board.h；独立 LCD 例程在自身目录保存 lcd_board.c/.h。
- 两个应用各自使用 LIOT_ADD_DISPLAY 和 cfg.lcdDev 选择设备，可分别调整频率、初始背光和复位延时；公共 API、器件驱动和平台后端仍共享。CMake 和现有 dzbj 测试包含路径同步调整。
- 同时按用户此前要求移除 demo/lcd/tests 电脑端测试和根 Makefile 调用，保留开发板测速及动画例程。

## 二十九、dzbj 例程目录收敛（2026-10-20）

- 用户确认按单一例程整理：app/src、app/inc 展开为 src、inc；driver 中 LVGL 适配移至 src/lvgl_port，GUI 页面移至 src/ui/generated 和 src/ui/watch_earth_2015，图片字体移至 assets。保留旧 GUI 可选配置，不删除资源；生成器导出资料不参与当前 CMake 构建。
- demo 中 sQSPI 入口拆至同级 examples/nrf54LM20B/demo/sqspi，拥有独立 CMake/Kconfig/prj.conf、构建和烧录脚本，产物为 gccout/demo_sqspi/v3.4.0/build。make sqspi 已切换入口；dzbj/download.sh --sqspi 兼容转发，旧输出目录不会自动搬迁。
- dzbj 中的 APP_SQSPI_TEST、APP_SQSPI_TEST_FREQ 已移除；独立 sQSPI 保留自身频率配置，默认 8MHz，不应用 LCD 驱动的 64MHz 补偿。
- LCD 公共验证移至 component/driver/lcd/tests；UI 验证移至 tests/dzbj/trial_ui；更新 make test 和脚本路径。空测试占位目录已清理，未恢复独立 lcd 的电脑端测试。
- 调试文档和图片归入 docs；原 SPI Flash sample.yaml 和无关板卡配置归入 docs/history。原目录变更记录保留为历史，当前目录以 README.rst 为准。
- 本轮验证：手表默认配置编译通过（Flash 757492 B、RAM 367144 B）；独立 sQSPI 编译通过（Flash 69372 B、RAM 14776 B）。迁移后的 LCD 公共验证、UI 验证通过；脚本语法、make 入口及烧录命令预览通过。未烧录、未提交 Git。

## 三十、移除 opensdk_api（2026-10-20）

- 按用户要求将 watch_clock.c/.h 迁至 component/kernel/lierda_api/liot_time，保留 watch_clock_set/get、日期校验和基于 Zephyr 单调时钟的软件走时，不改变 UI 线程限制或增加包装层。
- 应用改为包含 watch_clock.h；CMake 在 CONFIG_OPENSDK_TIME 开启时添加对应源码和头文件搜索目录；UI 回归脚本路径和框架文档同步更新。
- 原 opensdk_api 目录已清空并删除。历史章节中的旧路径仅为迁移记录。
- 验证：手表构建通过（Flash 757492 B、RAM 367144 B），时间编辑/日历与 UI 回归通过；比对迁移前源码确认仅修改头文件引用，头文件内容完全不变。尚未烧录、未提交 Git。

## 三十一、参考图片菜单生效（2026-10-21）

- 原因：默认 APP_LVGL_TRIAL=y 只接入手表页面和开机图；旧 GUI 的 app_stubs.c 实际显示彩条，菜单绑定为空，单纯搬运资源不会自动生成导航。
- 当前实现：主页 Set time 同行新增 Menu；src/ui/image_menu.c/.h 管理六张参考图片（电子吧唧、姿态、趣味、工资、定位、音乐）。Prev/Next 和左右滑动循环切换，Home 返回原手表页。单次手势等待释放，避免按住手指连续跨页；复用现有屏幕和同一图片控件，不新增全屏缓冲。
- 构建明确选择 assets/generated/images_opt 下对应六个文件，前五张为既有 4 位索引图，音乐资源仍为原有真彩色带透明度格式；未同时链接同名 images 原图。开机图保持原资源。FUN 源图本身是深色十字背景，已与原始 RGB565 图比较确认。
- 仅实现图片菜单和导航，不宣称已移植相册同步、姿态传感、工资计算、定位或音乐播放业务。APP_LVGL_TRIAL=n 的旧 GUI 入口仍为历史保留实现。
- 验证：默认手表目标构建通过，Flash 1471600 B / 2036 KB、RAM 367160 B / 511 KB；真实 LVGL 渲染六页并检查切换循环、返回、页面复用，使用 LVGL 输入处理验证左右手势和按住不重复切页，既有时间/触摸/背光回归通过。尚未实际烧录验证，未提交 Git。

## 三十二、触摸修复期间自动推入播放（2026-10-21）

- 用户补充触摸仍有问题，要求先自动切换图片，新图将旧图推出。默认 APP_IMAGE_MENU_AUTOPLAY=y，开机图后直接进入菜单播放；user_main 跳过 BL6178 初始化及输入注册，自动模式不创建手动按钮/手势绑定，避免异常触摸干扰。
- 每 3000ms 启动切换，500ms 缓入缓出；参数为 APP_IMAGE_MENU_INTERVAL_MS、APP_IMAGE_MENU_TRANSITION_MS。两个图片控件在同一父页面中同步水平移动，旧图 x=-offset、新图 x=360-offset；完成后交换控件角色并隐藏旧图，不新增全屏像素缓冲。动画未完成时忽略其他切换，离开菜单后定时器不切图。
- AUTOPLAY=n 恢复原手表启动及触摸初始化，Menu 中保留手动按钮/左右手势，使用相同推入动画。六张图片及业务未移植的限制与上一节相同。
- 本轮验证：自动播放目标编译通过（Flash 1460268 B、RAM 366952 B），自动/手动两种配置的 LVGL 回归通过；检查推入中间帧双图间距保持 360px、六页循环及离开菜单后暂停。最终增量构建通过。尚未烧录、未提交 Git。

## 三十三、区分菜单图片和体态执行页（2026-10-21）

- 用户确认原轮播第三张 _attitudefun_360x360 深色十字图是体态检测执行界面，不属于菜单。已从 image_menu 菜单表和当前模式构建列表移除，图片源文件和旧生成页保持保留。
- 菜单轮播更新为五页：电子吧唧、姿态检测、工资计算器、定位应用、MP3 播放器。计数由菜单表自动生成，保留自动推入效果和原有间隔。文档及现有 UI 回归循环数同步更新。
- 验证：五页轮播默认固件编译通过（Flash 1395380 B、RAM 366952 B）；自动和手动两种模式的循环/推入/导航回归通过。未烧录、未提交 Git。

## 三十四、应用头文件与源码放置（2026-10-21）

- 按用户要求移除 dzbj/inc：user_main.h、lcd_board.h 移至 src，与对应 .c 同目录；sdk_lvgl.h 移至 src/lvgl_port。UI 模块原有 .c/.h 同目录方式保留。
- CMake 将应用头文件搜索目录改为 src；LCD 公共验证及 UI 验证脚本移除旧 inc 搜索路径，使用现有 src 和 lvgl_port 路径。README、框架目录和 LCD 文档同步更新。此次仅整理文件位置，接口和运行行为不变。
- 验证：头文件内容与迁移前完全一致；手表编译通过（Flash 1395380 B、RAM 366952 B），LCD 公共接口和自动/手动 UI 回归通过。未烧录、未提交 Git。

## 三十五、移除仓库根目录 tests（2026-10-21）

- 用户认为仓库根 tests 目录不合理。实际目录为 tests（无 testsz），仅保存迁出的 dzbj UI 电脑端验证；已删除该目录及其中 README、host_test.c、run_host_test.py。
- 根 Makefile 的 make test 移除 UI 调用，保留 Aliro 和 LCD 公共接口的组件测试。同步清理当前文档中的 UI 测试路径；历史章节已完成的回归结果仍保留。
- 本次未更改固件源码或构建配置；后续手表图片、动画和触摸交互通过开发板验证。

## 三十六、SDK 文档与例程文档分开（2026-10-21）

- 按用户要求，将例程 docs/OPENSDK_FRAMEWORK.md、PORTING_DETAIL.md 移至仓库根 docs，对应 OpenSDK 架构和 Cat.1 到 Zephyr 的移植历史方案。
- 原例程 docs/history 整体移至根 docs/history/dzbj，保留 SPI Flash 样例清单和无关板卡配置，增加来源说明，不参与构建。
- dzbj/docs 只保留 DISPLAY_DEBUG、TOUCH_DEBUG、UI_TRIAL、LCD_PINOUT 和调试图片。README、组件设计及框架内部相对链接同步更新；此前记录中的旧位置为历史路径。
- 本轮仅整理文档，未修改固件或构建脚本，未提交 Git。
