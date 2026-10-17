# GC9B72动画与刷屏速度例程

本例程位于`examples/nrf54LM20B/demo/demo_lcd/`，独立运行，共用OpenSDK中的GC9B72驱动。默认360×360、RGB565、sQSPI 32MHz，不启动LVGL和触摸采样。上电默认播放目标30FPS的小球动画，原刷屏测速通过配置切换保留。

## 编译和烧录

在OpenSDK根目录执行：

```bash
make lcd       # 默认30FPS动画
make lcd-bench # 单独构建原刷屏测速模式
```

也可以进入例程目录执行：

```bash
./build.sh
./download.sh --dry-run  # 确认镜像路径
./download.sh            # 烧录已编译的默认动画
```

产物为`gccout/demo_lcd/v3.4.0/build/zephyr/zephyr.hex`，完整日志为`gccout/demo_lcd/v3.4.0/build.log`。烧录入口默认使用nrfutil，不重新编译；设备选择可以使用`./download.sh -- --dev-id <序列号>`。

串口沿用当前板级配置：230400波特率、8N1。

## 30FPS动画

画面为深色渐变网格和圆形边框，带高光的黄色小球在中央区域弹跳。水平周期4秒、垂直周期3秒，整段运动每12秒循环；位置根据真实经过时间计算。每帧恢复小球旧区域的背景，再画新位置，通过已有单缓冲执行完整360×360像素传输。

30FPS的帧周期为约33.333毫秒。播放采用绝对时间表，将周期分布为33333/33334微秒，不是在每次传输后固定再等33毫秒。绘制和传输都占用该预算；只等待剩余时间，因此不会因为累加传输耗时而显著降到15～20FPS。

如果一帧工作超过预算，记录`overruns`；落后于时间表时跳过过期时间槽并记录`skipped`，不反复补播旧帧。动画目标保持30FPS，实际能否达到取决于硬件和驱动耗时。每2秒输出一次：

```text
[LCD ANIM] target=30 actual=... FPS avg_work=... us overruns=... skipped=...
```

`actual`为统计窗口内成功写入次数/实际经过时间，包含帧间等待；`avg_work`包含CPU绘制和同步传输，不包含有意等待。写入失败立即停止。没有依赖TE信号同步扫描，日志帧率不能证明无撕裂。

帧率通过`prj.conf`中的`CONFIG_LCD_ANIMATION_FPS=30`配置，允许1～60。修改后重新编译、烧录即可，播放调度和跳帧计算均使用该配置值。也可不修改文件，临时构建15FPS版本：

```bash
./build.sh -- -DCONFIG_LCD_ANIMATION_FPS=15
./download.sh
```

临时覆盖仅用于本次构建；再次执行不带覆盖参数的`./build.sh`会恢复`prj.conf`里的设置。

动画模式为`CONFIG_LCD_DEMO_ANIMATION=y`。如需改为原测速模式，可以在本目录执行：

```bash
./build.sh -- -DCONFIG_LCD_DEMO_ANIMATION=n
```

根目录`make lcd-bench`将测速产物独立放在`gccout/demo_lcd/v3.4.0/benchmark/`，不覆盖默认动画。需要烧录该模式时，在本目录执行：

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
  -DCONFIG_LCD_DEMO_ANIMATION=n \
  -DCONFIG_OPENSDK_LCD_FREQ_HZ=8000000 \
  -DCONFIG_LCD_BENCH_FRAMES=60 \
  -DCONFIG_LCD_BENCH_REPEAT=n
```

| 配置 | 默认值 | 用途 |
| --- | --- | --- |
| `CONFIG_LCD_DEMO_ANIMATION` | y | 默认播放动画；关闭则运行测速 |
| `CONFIG_LCD_ANIMATION_FPS` | 30 | 动画目标帧率，范围1～60 |
| `CONFIG_OPENSDK_LCD_FREQ_HZ` | 32000000 | 驱动请求的总线频率，使用控制器支持的频率；可对比8/16/32MHz |
| `CONFIG_LCD_BENCH_FRAMES` | 120 | 每个场景的计时次数 |
| `CONFIG_LCD_BENCH_WARMUP_FRAMES` | 3 | 每个场景不计时的预热次数 |
| `CONFIG_LCD_BENCH_REPEAT` | y | 是否循环重测；关闭则只执行一轮 |

启动日志标注`requested_sQSPI`，表示配置请求值，不是仪器测得的时钟。

## 文件与依赖

- `demo_lcd.c`：独立用户入口、测试场景和统计。
- `lcd_animation.c/.h`：小球绘制、背景恢复、帧时间调度和实际帧率报告；复用已有全屏缓冲，不额外分配第二张全屏图片。
- `user_main.h`：提供唯一共享Zephyr入口需要的用户入口声明。
- `CMakeLists.txt`、`Kconfig`、`prj.conf`：只接入显示驱动和测速参数，保留轻量配置。
- `boards/*.overlay`：复用同级`demo_dzbj`中已验证的LCD接线，并关闭I2C22；硬件接线来源保持一致。
- `build.sh`、`download.sh`：指定本例程源码和产物路径，复用同级工程的环境配置及烧录实现。共享入口新增可选`APP_SOURCE_DIR`，原手表工程的默认路径与行为不变。
- `tests/`：用确定性时钟和显示替身检查预热排除、API/循环速率、计数越过32位边界、区域大小及失败中止；不据此推断真实硬件性能。

测速使用一个259200字节的完整源缓冲，显示驱动另有40行像素字节暂存区；未使用全屏双缓冲。第一版沿用现有40行分块策略，测试的是当前驱动路径，没有改写面板初始化序列。

## 已完成验证

NCS 3.4.0、`nrf54lm20dk/nrf54lm20b/cpuapp`动画模式干净编译通过；Flash 69432字节，RAM 306776字节。先前测速模式Flash 69648字节，RAM 306776字节。测速统计及动画主机测试通过，后者覆盖30FPS绝对调度、10秒运行无周期累积误差、慢传输下跳帧/超时、背景恢复、缓冲边界及错误停止。尚未烧录运行，实际播放帧率待串口日志确认。
