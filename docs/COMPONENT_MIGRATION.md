# 首轮组件归位与构建验证

> 2026-10-21 目录更新：dzbj 现为单一手表例程，入口在 `src/`、头文件与对应源码同目录、LVGL 适配在 `src/lvgl_port/`、页面在 `src/ui/`、资源在 `assets/`。sQSPI 已移至同级 `sqspi` 例程；LCD 公共测试位于仓库 `component/driver/lcd/tests/`；根目录 UI 电脑端测试已移除。以下旧目录和模式切换描述属于历史记录，当前用法以 dzbj 的 README.rst 为准。


日期：2026-10-16。范围：OpenSDK中的demo_dzbj；外部对照备份未修改。

## 1. 实际文件位置

| 迁移前（相对项目） | 迁移后（相对OpenSDK根目录） |
| --- | --- |
| `src/main.c` | 入口拆为`component/kernel/core/main.c`及项目`src/user_main.c`、`demo/src/user_main.c`，每个模式只选择一个用户入口 |
| `src/display/gc9b72.c/.h` | `component/driver/lcd/src/liot_lcdDev_GC9B72.c`；公共头与 API 见 [LCD 接口](LCD_DEVICE_API.md) |
| `src/touch/bl6178.c/.h` | `component/driver/tp/bl6178/` |
| 驱动中的LVGL注册/回调 | `examples/nrf54LM20B/demo/dzbj/src/lvgl_port/sdk_lvgl_display.c`、`sdk_lvgl_touch.c`；声明在项目`src/lvgl_port/sdk_lvgl.h` |
| `src/ui/trial_ui.c/.h` | `examples/nrf54LM20B/demo/dzbj/src/ui/` |
| `src/ui/watch_clock.c/.h` | `component/kernel/lierda_api/liot_time/watch_clock.c/.h` |
| `src/sqspi_test.c/.h` | 项目`demo/src/sqspi_test/sqspi_test.c`、`demo/inc/sqspi_test.h` |
| `lvgl/` | `component/thirdparty/lvgl/`，保持原有8.3.10源码 |
| `lv_conf.h`、`generated/`、`watch_earth_2015/` | 项目`src/lvgl_port/`下对应位置 |

旧`src/`已移走并退出构建。资源和LVGL核心经逐文件比对与备份一致；仅新增了第三方目录的OpenSDK CMake接入文件。已经放入实际文件的目标目录移除了此前占位文件。

## 2. 构建与配置

根Makefile是调用入口，实际编译继续使用NCS的CMake/Kconfig。项目CMake显式接入`component/`，自有源码不再使用递归扫描。

```bash
make build   # 默认手表应用
make sqspi   # 独立sQSPI测试
make test    # Aliro 和显示 API 主机回归
```

`component/Kconfig`的OPENSDK_*内部开关根据已有APP_*模式推导，项目Kconfig通过rsource接入。未增加第二套引脚配置，原overlay和工作频率保持不变。

`build.sh`支持将`--`之后参数传给CMake，输出目录可用BUILD_DIR覆盖。NCS_VERSION用于选择SDK及默认输出版本目录；切换SDK仍需匹配工具链。

| 模式 | HEX路径 | Flash | RAM |
| --- | --- | --- | --- |
| 默认应用 | `gccout/demo_dzbj/v3.4.0/build/zephyr/zephyr.hex` | 756844字节 / 36.30% | 367096字节 / 70.16% |
| sQSPI | `gccout/demo_dzbj/v3.4.0/sqspi/zephyr/zephyr.hex` | 69472字节 / 3.33% | 307760字节 / 58.82% |

两种模式均已执行pristine编译并通过。核对编译清单确认没有旧src引用，只有一个所选user_main，sQSPI模式没有编译LVGL核心和显示/触摸业务驱动。

构建仍报告NCS的NRF_PLATFORM_LUMOS弃用提示；sQSPI模式保留原有未使用静态函数提示。本轮未处理这些既有警告。

## 3. LVGL与驱动边界

显示驱动不再包含LVGL头文件，使用内部矩形和uint16_t像素接口。适配层负责LVGL注册、40行绘图缓冲、刷新统计与完成通知；像素接口显式标注输入存储是否交换字节，驱动仍负责生成线上字节序。

触摸驱动使用中立的点位和pressed状态结构，适配层转换为LVGL数据。原有延迟释放、队列消费、DOWN/MOVE/UP日志、I²C错误重试策略不变；未启用触摸固件升级。

显示初始化表和触摸I/O/帧解析路径与外部对照备份文本比对一致。软件时钟迁入共享目录后仍保留watch_clock_*接口和UI线程限制，没有改变走时模型。

## 4. 验证与限制

- 现有显示主机测试通过：窗口、分块、RGB565、非4字节对齐源、PM平衡及错误路径；增加对字节交换输入的验证。
- 现有UI主机测试通过：开机图、主页、时间编辑/日历、导航、触摸状态、PWM失败回滚及页面复用。
- 默认应用与sQSPI模式编译通过，RAM基线未增加；尚未烧录验证，不能据此认定当前触摸硬件/固件已恢复。
- GUI Guider完整历史业务界面仍依赖未迁入的业务模块，保留资源未等于完成该模式移植。本轮验收默认LVGL试用应用和独立sQSPI模式。
- 本轮完成目录、构建和图形边界拆分。统一sdk_*公共服务、初始化状态、通用设备操作表及独立Zephyr HAL尚待实施；器件驱动当前仍直接调用Zephyr接口，触摸边界仍使用现有显示尺寸常量。
- 不复制NCS/工具链，不修改外部dzbj_demo备份，不改动用户新增的examples/nrf54LM20B和basePkg下toolchain占位目录；当前变更统一记录在`open_sdk`分支。

后续设计见[组件开发设计](COMPONENT_DEVELOPMENT_DESIGN.md)。

## 5. 按硬件型号归档（2026-10-17）

项目目前位于`examples/nrf54LM20B/demo/dzbj/`。该硬件目录原有的`board_doc`及其他demo不受影响；共享驱动、LVGL及软件时钟仍留在根`component/`下。

CMake及脚本查找根目录的相对路径调整为上溯三级，Kconfig接入`../../../component/Kconfig`。根Makefile的build/sqspi/test入口和主机测试中的共享组件路径同步更新。默认产物仍为`gccout/demo_dzbj/v3.4.0/build`及`sqspi`，不迁移历史输出目录。

用户已reset上轮提交，本轮目录与构建调整保留在工作区，未自动创建新提交。外部对照备份不变。

归档后的两种模式pristine编译均通过，内存占用与上一轮相同；显示/UI主机回归和烧录命令预览通过。未实际烧录，未提交Git。

## 6. 工程更名（2026-10-17）

工程目录现为`examples/nrf54LM20B/demo/dzbj/`，项目标识与构建/烧录脚本默认输出同步为`demo_dzbj`。新版应用产物位于`gccout/demo_dzbj/v3.4.0/build`，独立sQSPI产物位于同版本的`sqspi`目录。旧`gccout/dzbj_demo`保留为历史输出，不自动移动或删除，避免把旧缓存视为新项目产物。外部对照备份仍为`/home/rogen/zephyrproject/dzbj_demo`。

2026-10-17：用户确认更名后的demo_dzbj工程已编译、烧录通过，当前布局及此前reset后保留的组件拆分变更统一提交至open_sdk分支。历史记录中的“未提交”“尚未烧录”描述为当时状态。

## 7. demo分类目录与硬件资料（2026-10-17）

用户将各示例归入`examples/nrf54LM20B/demo/`；主工程当前为其中的`demo_dzbj/`。CMake和脚本查找OpenSDK根目录上溯四级，Kconfig接入`../../../../component/Kconfig`，根Makefile及文档入口同步新路径。`board_doc`收录用户下载的0.7.0硬件设计包和v1.0.2硬件用户指南。

此次只调整路径并提交硬件文档，采用独立目录进行CMake配置检查，不覆盖已验证的构建产物，不实际烧录。

## dzbj 单一例程整理（2026-10-20）

当前目录以 [dzbj README](../examples/nrf54LM20B/demo/dzbj/docs/demo_dzbj.md) 为准。应用展开为 src/inc，LVGL 适配进入 src/lvgl_port，页面进入 src/ui，资源进入 assets；底层 sQSPI 测试独立到同级 sqspi。LCD 电脑端验证位于 component/driver/lcd/tests；UI 电脑端测试已移除。旧的 SPI Flash 样例配置与无关板卡资料当时归档至仓库 docs/history/dzbj；该历史目录已于 2026-11-10 清理。

手表的默认构建和输出保持不变；`make sqspi` 使用独立源码及 gccout/demo_sqspi/v3.4.0/build 输出。历史输出不自动迁移。dzbj/download.sh --sqspi 兼容转发至独立例程。

## 公共时间接口归并（2026-10-20）

watch_clock.c/.h 已迁至 component/kernel/lierda_api/liot_time，应用使用 watch_clock.h。删除空的 opensdk_api 目录，更新 CMake 和 UI 回归路径。保留 watch_clock_set/get 和原有走时行为，不增加包装层；CONFIG_OPENSDK_TIME 仍控制是否编译时间组件。

## 文档归位（2026-10-21）

OpenSDK 框架方案移至 [OPENSDK_FRAMEWORK.md](OPENSDK_FRAMEWORK.md)，早期 Cat.1 显示/触摸移植方案移至 [PORTING_DETAIL.md](PORTING_DETAIL.md)。原 SPI Flash 样例及无关板卡资料当时移至根 docs/history/dzbj，仅作历史查阅；该归档后于 2026-11-10 清理。dzbj/docs/demo_dzbj.md 汇总例程操作和接线，project_memory.md 汇总问题及解决方式。
