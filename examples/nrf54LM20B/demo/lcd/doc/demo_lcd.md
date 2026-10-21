# GC9B72动画与刷屏速度例程

本例程位于`examples/nrf54LM20B/demo/lcd/`，独立运行，共用OpenSDK中的GC9B72驱动。默认360×360、RGB565、sQSPI 32MHz，不启动LVGL和触摸采样。当前默认开启连续全屏图像刷新测试，小球动画和原刷屏测速通过配置切换保留。

## 编译和烧录

在OpenSDK根目录执行：

```bash
make lcd       # 按 prj.conf 构建，当前为连续全屏图像刷新测试
make lcd-bench # 单独构建原刷屏测速模式
```

也可以进入例程目录执行：

```bash
./build.sh
./download.sh --dry-run  # 确认镜像路径
./download.sh            # 烧录已编译的例程
```

产物为`gccout/demo_lcd/v3.4.0/build/zephyr/zephyr.hex`，完整日志为`gccout/demo_lcd/v3.4.0/build.log`。烧录入口默认使用nrfutil，不重新编译；设备选择可以使用`./download.sh -- --dev-id <序列号>`。

串口沿用当前板级配置：230400波特率、8N1。

## 连续全屏图像刷新测试

在 `prj.conf` 中开启：

```ini
CONFIG_LCD_VIDEO_BENCH=y
```

优先级为：全屏图像测试 → 小球动画 → 原静态测速。关闭此开关（`n`）后，原来的动画/测速选择恢复。
小球目标帧率及局部刷新由 `CONFIG_LCD_ANIMATION_FPS`、`CONFIG_LCD_ANIMATION_PARTIAL` 控制，切换测试模式无需修改这两个配置。

测试逐帧生成连续变化的 RGB565 蓝绿、灰紫柔和渐变色块，每帧调用像素数组写接口传输完整 360×360 图像，共 **259200 字节/帧**。
画面通过周期 smoothstep 平滑插值产生，颜色与运动在循环边界连续，色彩采用中低亮度范围。`VIDEO_SPEED_MULTIPLIER=2` 控制相位步进，一个完整周期为 512 帧；实际周期秒数取决于实测帧率。全屏传输量和计时方式保持不变。

屏幕顶部显示 `FPS xx.xx`：首次统计前显示 `FPS --.--`，在测量阶段约每秒更新，统计成功完成的整帧数除以实际经过时间，包含图像生成、文字绘制、同步传输和循环开销。每轮结束后采用该轮 `e2e_fps`，随下一帧显示；预热与轮间串口报告不计入窗口。它不是配置的目标 FPS，也不是面板扫描频率。文字直接绘制到现有 RGB565 缓冲，随全屏一起发送，不增加传输次数或全屏缓存；不足一秒且不循环的短测可能结束于首次更新前。

### sQSPI 纯传输极限测试

在 `prj.conf` 开启 `CONFIG_LCD_VIDEO_TX_ONLY=y` 和其依赖 `CONFIG_LCD_VIDEO_BENCH=y` 后，每轮在计时前准备好渐变图片及上一轮 FPS，然后连续发送相同的完整像素数组。画面看起来静止，每次实际仍发送 360×360 RGB565 数据，不使用纯色填充或局部刷新。测速期间不生成图片、不绘制文字、不串口打印、不限帧；保留当前驱动的打包、分块、命令及同步等待，因此测量的是当前驱动路径的全屏传输能力。

屏幕 FPS 每轮更新一次，显示上一轮 `e2e_fps`，默认每轮 120 帧；第一轮显示占位符。请保持 `CONFIG_LCD_BENCH_REPEAT=y` 以便持续看到结果。`tx_fps` 表示写屏接口耗时对应的速率，`e2e_fps` 包括计时循环开销，`render_avg` 在此模式为 0。串口启动日志明确标注 `mode=TX_ONLY`。若要恢复逐帧生成、每秒更新 FPS 的渐变动画，设置 `CONFIG_LCD_VIDEO_TX_ONLY=n`。

当前改为 64 MHz 像素传输测试配置，待上板验证。4 线 SDR 的理想像素带宽为 32 MB/s，全屏理论下限 8.1 ms、上限约 123.46 帧/秒；实测还受打包、命令和事务间隔影响。该测试不直接测量 SCK 频率或面板扫描 Hz。32 MHz 是此前已验证的硬件基线，对应理论下限 16.2 ms、上限约 61.73 帧/秒。

### 64 MHz 配置及验证

Nordic 的 [nRF54L sQSPI 移植说明](https://nrfconnectdocs.nordicsemi.com/ncs/latest/nrfxlib/softperipheral/doc/sQSPI/sqspi_nrf54L_series_porting_v1_2_1.html) 列出 64 MHz 需要 E0E1 引脚驱动、`GPIOHSPADCTRL.BIAS=0x6`、`sample_delay_cyc=0`。本机 NCS 的 nrfxlib 已提供 sQSPI v1.2.1，MSPI 适配层却固定采样延迟为 1 且没有配置 BIAS，不能只修改频率就认为满足高速条件。此前引脚 E0E1 和 FLPR 128 MHz PLL 已配置。

本次修改如下：

- LCD 频率配置范围扩展到 64 MHz；32 MHz 以上只接受精确的 64000000，避免中间请求值被底层整数分频后误认为同频输出。
- 独立 LCD 例程 `prj.conf` 使用 64000000，独立例程设备树同步声明 64 MHz；手表例程仍保持原有 32 MHz 配置。
- 初始化、CASET/RASET 等寄存器事务使用 8 MHz；像素 RAMWR 事务使用 64 MHz。RAMWR 中单线命令/地址头也随该事务使用 64 MHz，然后进入四线数据阶段。
- LCD 已接入公共设备接口，应用通过 `LIOT_ADD_DISPLAY` 和 `cfg.lcdDev` 选择驱动，参见 [LCD 设备接口](../../../../../docs/LCD_DEVICE_API.md)。64 MHz 配置位于完整的 Zephyr 后端 `component/kernel/port/zephyr/liot_lcd_port.c`，不再位于面板协议文件或独立高速启动文件中；统一初始化根据频率配置在总线配置成功后开启高速路径。
- 该后端文件保留公开 nrfx 配置 API 的链接包装 `nrf_sqspi_dev_cfg`，因为 SDK 每次传输都会重写采样延迟。该入口在已有 MSPI 锁和运行时恢复之后补齐 delay=0，并重新应用 BIAS；初始化未开启高速路径时拒绝 64 MHz 请求。不修改 SDK 文件或私有结构。低速配置原样透传；BIAS 在高速使用后保持 0x6，不在每条低速命令之间反复切换全端口状态。
- 高速适配仅在 LCD 请求大于 32 MHz 时链接，限定安全域 nRF54L/sQSPI 构建。升级 NCS 时需要复核公开 API、MSPI 调用路径和高速配置；若 SDK 原生加入此支持，应取消该包装，避免重复维护。

烧录后应看到：

```text
sQSPI 64 MHz enabled: sample_delay=0 BIAS=0x6
Bus clocks: commands=8000000 Hz, pixels=64000000 Hz
```

这些日志表示初始化已选择高速路径并设置 BIAS，不是测量仪器确认；采样延迟在每次高速事务配置时应用。用示波器检查像素事务 SCK 周期约 15.625 ns、半周期约 7.8125 ns，寄存器事务仍应是 8 MHz；逻辑分析仪采样率不足会导致混叠，不能据此判定 SCK 波形异常。高速模式下 P2 的 E0E1 供 sQSPI 独占，其余引脚使用标准/高驱动；LCD RST 默认标准驱动。芯片控制器支持 64 MHz 不等于当前 GC9B72 模组及排线已验证该速率，如波形恢复而仍花屏，需要结合屏幕时序规格和屏端模拟波形继续排查。

回退到此前已验证的速率只需将 `CONFIG_OPENSDK_LCD_FREQ_HZ=32000000` 后重新编译，高速包装不会链接。可临时覆盖：

```bash
./build.sh -- -DCONFIG_OPENSDK_LCD_FREQ_HZ=32000000
```

该命令的 CMake 配置会保留在当前构建目录；恢复时显式指定 `-DCONFIG_OPENSDK_LCD_FREQ_HZ=64000000`。

64 MHz 测试固件已编译通过（Flash 70540 字节、RAM 306776 字节）；最终 ELF 确认 MSPI 传输调用进入高速包装，主机回归通过，尚未烧录验证。产物为 `gccout/demo_lcd/v3.4.0/build/zephyr/zephyr.hex`。
不走纯色填充接口，不做局部刷新，不受 `LCD_ANIMATION_FPS` 限制，也不主动限速或跳帧。
复用原来的单个全屏缓冲，没有增加第二个画布。

这模拟的是**未压缩视频逐帧全屏送显**的工作负载；没有读取视频文件，也不包含 JPEG/H.264 解码、存储或网络取帧耗时。
实际视频播放帧率还取决于这些处理，不能将此结果等同于某种视频格式的解码播放能力或面板扫描 Hz。

每轮沿用以下参数，预热不计入统计；开启重复时不插入两秒停顿，序列号连续递增，仅在轮间打印结果：

```ini
CONFIG_LCD_BENCH_FRAMES=120
CONFIG_LCD_BENCH_WARMUP_FRAMES=3
CONFIG_LCD_BENCH_REPEAT=y
```

串口输出字段：

| 字段 | 含义 |
| --- | --- |
| `render_avg` | 生成一帧图像的平均耗时 |
| `tx_avg / tx_min / tx_max` | 同步全屏像素写接口的平均、最短、最长耗时，含驱动打包和总线命令开销 |
| `frame_avg / frame_min / frame_max` | 生成加传输的单帧处理耗时 |
| `tx_fps` | 仅按同步传输耗时折算的全屏写入次数/秒 |
| `e2e_fps` | 当前统计窗口内的实际整帧吞吐率，含生成、传输、测量循环开销 |
| `payload` | 按 `e2e_fps` 计算的像素有效载荷 KiB/s |

预热、轮间串口报告不计入以上窗口。任一写入失败立即停止，不输出把失败帧计入成功帧的 FPS。
比较纯色与图片路径时，可用 `make lcd-bench` 的 `solid_full`、`pixels_full` 对照这里的 `tx_fps`；
评估 MCU 同时生成图像并送显的速度则看 `e2e_fps`。

```bash
./build.sh
./download.sh
# 返回小球模式（保留现有帧率和刷新区域配置）：
./build.sh -- -DCONFIG_LCD_VIDEO_BENCH=n -DCONFIG_LCD_DEMO_ANIMATION=y
```

构建命令行覆盖会保留在缓存中，需要恢复 `prj.conf` 配置时使用 `./build.sh -p always`。

## 小球动画模式与120FPS目标

画面为深色渐变网格和圆形边框，带高光的黄色小球在中央区域弹跳。移动速度提高为原来的3倍：水平周期约1.333秒、垂直周期1秒，整段运动每4秒循环；位置根据真实经过时间计算。刷新率配置保持不变。

小球界面顶部也显示 `FPS xx.xx`。首次统计前显示占位符，随后约每 2 秒更新，与串口 `actual` 相同，按成功完成的动画帧数除以实际时间计算，包含绘制、传输、等待帧期限和循环开销。支持全屏和局部两种模式；局部模式仅在数字更新时将文字区域并入该帧的刷新矩形，清除旧数字，不增加写屏次数。数字放在小球运动范围上方，复用已有帧缓冲及 `lcd_fps_overlay.h` 点阵字体。

当前工作配置保留用户选择的小球模式：`CONFIG_LCD_VIDEO_BENCH=n`、`CONFIG_LCD_DEMO_ANIMATION=y`，同时关闭其依赖项 `CONFIG_LCD_VIDEO_TX_ONLY`；帧率显示适用于用户配置的目标 FPS、局部或全屏模式。启动 `./build.sh` 后用 `./download.sh` 烧录即可观察。

启动时先生成完整背景和初始小球，并同步写入一帧360×360画面。该次初始化不计入播放速率。之后每帧：

1. 计算覆盖小球旧、新位置的最小轴对齐矩形，并限制在屏幕边界内。
2. 在内存画布中恢复旧位置背景，再画新小球。
3. 从画布中读取这个矩形的像素，只发送该区域；其余屏幕像素保持不变。

小球半径20像素，低延迟运行时区域通常约41～42像素见方，约3.4～3.5KB；全屏则为259200字节。发生较大跳帧时矩形自动扩大，完整覆盖旧球和新球，避免留下拖尾。

显示驱动的`gc9b72_write_area_strided()`接收区域左上角像素指针和源行跨度。画布每行仍是360个像素，驱动逐行选取区域内的列，再通过已有40行暂存区发送；不能把画布中的局部区域直接当成连续的小图片。没有新增全屏缓冲或额外的矩形拷贝缓冲，原连续写入接口仍保留供测速和LVGL使用。

120次写入/秒对应约8.333毫秒预算。播放采用绝对时间表，分布为8333/8334微秒；绘制和传输占用该预算，仅等待剩余时间。超时记为`overruns`，落后时间表则跳过过期时间槽并记为`skipped`，不积压旧帧。每2秒输出：

```text
[LCD ANIM] target=120 actual=... FPS avg_work=... us avg_bytes=... overruns=... skipped=...
```

- `actual`：成功区域写入次数/统计窗口实际经过时间，包含有意等待。
- `avg_work`：每次绘制和同步传输的平均耗时，不含有意等待。
- `avg_bytes`：每次传输的平均像素字节数，可用于确认局部刷新确实减少了数据量；不包括启动全屏帧。
- `overruns/skipped`：超出预算和跳过的时间槽数；传输失败立即停止。

这些数值衡量MCU到显示控制器的写入速度，不能证明面板扫描频率达到120Hz。未使用TE扫描同步，实际动画流畅度及撕裂情况需上板确认。

局部刷新 120 FPS 的动画配置示例（先关闭视频测试）：

```ini
CONFIG_LCD_VIDEO_BENCH=n
CONFIG_LCD_DEMO_ANIMATION=y
CONFIG_LCD_ANIMATION_FPS=120
CONFIG_LCD_ANIMATION_PARTIAL=y
```

帧率允许1～120，修改后重新编译、烧录。例如保持局部刷新，临时改成60次写入/秒：

```bash
./build.sh -- -DCONFIG_LCD_VIDEO_BENCH=n -DCONFIG_LCD_DEMO_ANIMATION=y -DCONFIG_LCD_ANIMATION_PARTIAL=y -DCONFIG_LCD_ANIMATION_FPS=60
./download.sh
```

全屏30FPS对比模式可以构建到独立目录，不覆盖默认局部刷新产物：

```bash
BUILD_DIR=../../../../gccout/demo_lcd/v3.4.0/full_compare ./build.sh -- \
  -DCONFIG_LCD_VIDEO_BENCH=n -DCONFIG_LCD_DEMO_ANIMATION=y -DCONFIG_LCD_ANIMATION_PARTIAL=n -DCONFIG_LCD_ANIMATION_FPS=30
BUILD_DIR=../../../../gccout/demo_lcd/v3.4.0/full_compare ./download.sh
```

默认增量编译；CMake命令行覆盖会保留在该输出目录的缓存中。需要恢复`prj.conf`里的设置时，执行`./build.sh -p always`清理后全量编译。根目录对应命令为`make lcd PRISTINE=always`，首次构建无需额外参数。

动画模式为`CONFIG_LCD_DEMO_ANIMATION=y`。如需改为原测速模式，可以在本目录执行：

```bash
./build.sh -- -DCONFIG_LCD_VIDEO_BENCH=n -DCONFIG_LCD_DEMO_ANIMATION=n
```

根目录`make lcd-bench`将测速产物独立放在`gccout/demo_lcd/v3.4.0/benchmark/`，不覆盖默认产物。需要烧录该模式时，在本目录执行：

```bash
BUILD_DIR=../../../../gccout/demo_lcd/v3.4.0/benchmark ./download.sh
```

测速模式上电后依次测试下面三个场景，默认每轮结束暂停2秒后重测。

## 测试场景

| 名称 | 测试内容 | 每次有效像素数据 |
| --- | --- | --- |
| `solid_full` | 红、绿、蓝、白、黑依次全屏填充，驱动生成像素字节 | 259200字节 |
| `pixels_full` | 预先生成全屏棋盘格，反复传输同一RGB565缓冲 | 259200字节 |
| `pixels_120x120` | 在屏幕中心反复写入120×120棋盘格 | 28800字节 |

每项先清屏、准备缓冲并预热3次，之后连续计时120次。清屏、图案生成、预热、结果打印及轮间暂停不计入结果。缓冲场景重复传输同一图案，因此肉眼画面不一定变化；它测量传输完成速度。

## 日志含义

每项输出如下字段，具体数值需在实机运行后获取：

```text
[LCD BENCH] pixels_full area=360x360 bytes/frame=259200 warmup=3
[LCD BENCH] pixels_full frames=120 errors=0 avg=... us min=... us max=... us
[LCD BENCH] api_fps=... wall_fps=... payload=... KiB/s wall=... us
```

- `avg/min/max`：一次同步写入调用的平均、最小、最大耗时，单位微秒。包含CPU像素打包、窗口命令、分块传输、设备运行时电源管理及调用期间的抢占时间。
- `api_fps`：成功调用次数 / 这些调用的累计耗时。
- `wall_fps`：成功调用次数 / 整段测试循环的实际耗时，还包含循环、计时和统计开销。
- `payload`：有效像素字节数 / 整段循环实际耗时，单位KiB/s（1KiB=1024字节）。协议命令字节不计入有效载荷，但命令传输时间包含在耗时中。
- 局部场景的fps表示每秒完成的120×120区域写入次数，不能直接当成全屏刷新率。

计时使用硬件64位cycle计数及Zephyr的周期→微秒转换。统计区间不逐帧打印日志；发生写入错误立即输出失败序号和错误码，中止本轮及后续测试，不输出把失败帧算成成功的速率。

这里的fps是MCU到显示控制器的同步写入完成速度，**不是面板扫描频率或无撕裂画面的帧率**。作为数量级参考，32MHz、四数据线、SDR的纯像素理论带宽为16MB/s，对应约61.7次360×360 RGB565全屏写入/秒；实际还受命令、CPU和驱动开销影响。

## 修改参数

默认值在本例程`prj.conf`中；可以通过CMake参数临时覆盖：

```bash
./build.sh -- \
  -DCONFIG_LCD_VIDEO_BENCH=n -DCONFIG_LCD_DEMO_ANIMATION=n \
  -DCONFIG_OPENSDK_LCD_FREQ_HZ=8000000 \
  -DCONFIG_LCD_BENCH_FRAMES=60 \
  -DCONFIG_LCD_BENCH_REPEAT=n
```

| 配置 | 默认值 | 用途 |
| --- | --- | --- |
| `CONFIG_LCD_DEMO_ANIMATION` | y | 默认播放动画；关闭则运行测速 |
| `CONFIG_LCD_ANIMATION_FPS` | 120 | 动画目标写入次数/秒，范围1～120 |
| `CONFIG_LCD_ANIMATION_PARTIAL` | y | 启动全屏一次，此后只写旧、新小球的包围矩形；关闭则每帧全屏 |
| `CONFIG_OPENSDK_LCD_FREQ_HZ` | 32000000 | 驱动请求的总线频率，使用控制器支持的频率；可对比8/16/32MHz |
| `CONFIG_LCD_BENCH_FRAMES` | 120 | 每个场景的计时次数 |
| `CONFIG_LCD_BENCH_WARMUP_FRAMES` | 3 | 每个场景不计时的预热次数 |
| `CONFIG_LCD_BENCH_REPEAT` | y | 是否循环重测；关闭则只执行一轮 |

启动日志标注`requested_sQSPI`，表示配置请求值，不是仪器测得的时钟。

## 文件与依赖

- `src/demo_lcd.c`：独立用户入口、测试场景和统计。
- `src/lcd_animation.c/.h`：小球绘制、背景恢复、帧时间调度和实际帧率报告；复用已有全屏缓冲，不额外分配第二张全屏图片。
- `src/lcd_video_bench.c/.h`：连续变化的全屏图像、生成/传输分离计时及整帧吞吐率报告。
- `src/user_main.h`：提供唯一共享Zephyr入口需要的用户入口声明。
- `CMakeLists.txt`、`Kconfig`、`prj.conf`：只接入显示驱动和测速参数，保留轻量配置。
- `boards/*.overlay`：复用同级`dzbj`中已验证的LCD接线，并关闭I2C22；硬件接线来源保持一致。
- `build.sh`、`download.sh`：指定本例程源码和产物路径，复用同级工程的环境配置及烧录实现。共享入口新增可选`APP_SOURCE_DIR`，原手表工程的默认路径与行为不变。

测速使用一个259200字节的完整源缓冲，显示驱动另有40行像素字节暂存区；未使用全屏双缓冲。第一版沿用现有40行分块策略，测试的是当前驱动路径，没有改写面板初始化序列。

## 已完成验证

2026-10-20：按用户要求移除本例程的 `tests/` 电脑端测试及根 Makefile 中的调用。现在通过编译、烧录，在开发板上验证各测试模式，读取屏幕和串口的实际 FPS。以下保留此前验证的历史记录。

NCS 3.4.0、`nrf54lm20dk/nrf54lm20b/cpuapp`默认120次写入/秒局部刷新版本已干净编译通过；Flash 69800字节，RAM 306776字节，RAM较原动画不变。

主机测试覆盖120/30FPS局部模式和30FPS全屏模式；模拟屏幕保留未刷区域，逐次重建并比对画面，检查拖尾、局部源行跨度、长跳帧后的较大矩形、边界、初始化与传输错误。驱动回归另验证带行跨度的数据在40行分块边界处正确打包、交换字节、PM平衡与参数错误。真实硬件写入率尚未测量，不能将模拟测试结果作为实测120FPS。

2026-10-20：新增连续全屏图像测试，主机测试覆盖模式选择、逐帧图像变化、完整像素写路径、计时分离、预热及失败中止；硬件实测 FPS 待烧录后确认。

当前全屏图像测试版本已编译通过：Flash 69916 字节、RAM 306776 字节，RAM 占用不变。尚未上板测量。

2026-10-20：画面调整为柔和的平滑渐变，主机检查空间相邻像素、相邻帧、相位循环及序号溢出边界的连续性；所测相邻像素和边界帧的 RGB565 各颜色通道变化最多一个量化等级。画面生成算法变化会影响 `render_avg/e2e_fps`，对比传输能力仍以 `tx_fps` 为准。

同日增加屏幕实测 FPS 标签，测试验证标签随实际传输耗时更新、预热不计数且无额外写屏；目标编译通过，Flash 70448 字节、RAM 306776 字节。尚未烧录验证。

## 源码目录（2026-10-21）

例程所有 .c/.h 集中在 src，同功能声明与实现放在一起，根目录只保留构建配置和脚本：

```text
lcd/
├── src/
│   ├── demo_lcd.c          # 用户入口及基础测速
│   ├── user_main.h
│   ├── lcd_board.c/.h      # 设备选择和初始化配置
│   ├── lcd_animation.c/.h  # 小球动画
│   ├── lcd_video_bench.c/.h # 全屏图像和传输测试
│   └── lcd_fps_overlay.h   # FPS 字体和绘制辅助
├── boards/
├── doc/demo_lcd.md
├── CMakeLists.txt、Kconfig、prj.conf
└── build.sh、download.sh
```

构建命令及产物目录不变，CMake 从 src 编译应用源码并提供该目录的头文件搜索路径。
