# dzbj_demo 项目工作总结

更新日期：2026-10-14。依据当前工作区 Git diff、驱动代码及实机反馈整理。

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
- 初始化检查设备就绪及 GPIO 配置结果，ID 通信最多尝试 3 次；全部失败返回错误，主程序不注册触摸输入设备。回调先注册，再启用物理下降沿中断
- 已参考原工程补齐 `0A F5 B8` 命令及 `0x00` 响应读取、触摸帧前置 `01 01` 写入。原先超时的硬件原因已确认为 VDD_EXT 未供电；芯片 ID 本身仍待确认
- 校验单点、事件及 360×360 坐标范围；DOWN/MOVE 上报按压，UP/NONE 上报释放；无效帧或传输失败取消残留按压，不将越界坐标钳位到屏幕边缘
- 可选 `CONFIG_APP_TOUCH_POLL_TEST` 提供串行轮询、计数及原始帧诊断，目前已关闭。完整排查过程见下文问题6～9及 `TOUCH_DEBUG.md`

### 2.4 主程序与构建配置

- `src/main.c`：lv_init → gc9b72_init → 可选纯色测试 → gc9b72_lvgl_register → bl6178_init → 成功时 bl6178_lvgl_register → 试用 `trial_ui_init` / 原应用 `setup_ui` → lv_task_handler 主循环
- `prj.conf`：MSPI/GPIO/I2C/PWM/PM 配置，堆内存 280KB
- `CMakeLists.txt`：外挂 LVGL 8.3.9 源码 + GUI Guider 生成代码
- 新增 `gc9b72_fill(uint16_t rgb565)`；`CONFIG_APP_LCD_COLOR_TEST=y` 时，LVGL 注册前依次填充红 `0xF800`、绿 `0x07E0`、蓝 `0x001F`，各保持 1 秒，绕过 LVGL 绘制但复用底层写屏路径
- 当前 `CONFIG_APP_SQSPI_TEST=n`，运行显示应用；纯色测试开启。`CONFIG_APP_SQSPI_TEST_FREQ=8000000` 仅影响独立 sQSPI 测试，不影响显示驱动频率
- 2026-10-14 按用户同意的前三阶段启用 `CONFIG_APP_LVGL_TRIAL=y`：独立首页、触摸验证页、亮度设置页，详见 `UI_TRIAL.md`。试用界面不编译原生成UI资源，改为 `n` 可恢复原应用

### 2.5 LVGL 三阶段试用界面（2026-10-14）

- `src/ui/trial_ui.c`：创建并复用三页，不使用切换动画；首页显示运行时间和输入可用状态，触摸页显示坐标、按压/释放计数、绿色触点及按钮点击数；设置页提供10%～100%亮度滑块及10/50/100%快捷按钮
- `bl6178_get_input_status()`：仅UI线程使用，读取实际送入LVGL的坐标/状态/累计次数；不直接从界面读取I2C或操作工作队列
- `gc9b72_set_brightness()` 由void改为返回错误码，成功后更新占空比缓存，`gc9b72_get_brightness()`返回最近成功值。界面写入失败回滚显示；数值不表示测得的光学亮度，不保存Flash，重启恢复95%
- 页面及PWM操作集中在UI线程，50ms定时器更新诊断显示，未改变输入读取周期；`CONFIG_APP_TOUCH_POLL_TEST=n`，仍需验证真实中断输入
- 试用版和关闭试用的原界面版本均已编译通过（后者使用独立临时构建目录，`build/` 保留试用版）；本机真实LVGL测试通过导航、点击计数、触点/状态、PWM失败回滚和预设、100次页面切换复用，并检查三页圆形渲染预览。尚未上板验证，验收步骤见 `UI_TRIAL.md`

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
