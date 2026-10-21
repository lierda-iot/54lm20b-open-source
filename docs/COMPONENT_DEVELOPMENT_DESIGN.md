# OpenSDK组件开发设计

> 2026-10-21 目录更新：dzbj 现为单一手表例程，入口在 `src/`、头文件与对应源码同目录、LVGL 适配在 `src/lvgl_port/`、页面在 `src/ui/`、资源在 `assets/`。sQSPI 已移至同级 `sqspi` 例程；LCD 公共测试位于仓库 `component/driver/lcd/tests/`，UI 测试位于 `tests/dzbj/trial_ui/`。以下旧目录和模式切换描述属于历史记录，当前用法以 dzbj 的 README.rst 为准。


日期：2026-10-16。状态：分阶段实施中；已完成的目录、入口及LVGL拆分见[组件迁移记录](COMPONENT_MIGRATION.md)。

适用仓库：`/home/rogen/zephyrproject/open_sdk`，目标平台：nRF54LM20B / NCS / Zephyr。

参考目录：`D:\WorkSpace\Lierda\SVN\branch\nRF54L\LM20B\doc\cat.1_prj\cat1.bis_opencpu_internal\components`。

## 1. 结论与本次范围

采用参考SDK的“平台底座 → 系统适配与公共API → 器件驱动 → 项目应用”组织方式，在Zephyr上实现自有组件。参考工程的Cat.1预编译库、镜像入口、内存映射及固件打包规则均不直接移植。

当前项目已整体迁入`examples/nrf54LM20B/demo/dzbj/`并编译通过，已开始将器件驱动、软件时钟和LVGL核心接入`component/`。第一阶段围绕已存在的显示、触摸、LVGL和手动时间功能完成分层，不一次性复制参考SDK的全部API。

本文最初为设计评审稿；当前已按迁移记录完成首轮代码归位及构建接入，NCS和工具链仍未复制。2026-10-20 LCD 已按 [LCD 设备接口](LCD_DEVICE_API.md) 实现；其公共 API 使用 liot_lcd 命名，替代早期 sdk_display 规划。其余设计中的文件、符号及配置名仍为实施约定，不表示已经存在。

## 2. 参考components的实际结构与开发方式

以下结论来自本地参考源码及Makefile检查；它们与后文的新平台设计建议分开说明。

| 参考目录 | 已检查的实现方式 | 本项目采用方式 |
| --- | --- | --- |
| `components/Makefile` | 固定接入kernel/basePkg/precfg/driver，按`BUILD_COMP_*`接入其余组件 | 保留组件选择思想，使用CMake与Kconfig |
| `basePkg/` | 按MODEMPKG选择底包，收集`lib/*.a`，读取分区/内存配置并组合BL/AP/CP/APP镜像 | 继续使用外部NCS作为平台底座；不链接Cat.1底包库 |
| `kernel/core/` | `main.c`手动初始化RW/ZI、建立应用头、创建应用任务后调用`user_main()` | 使用唯一Zephyr入口；保留SDK初始化及用户入口的职责划分 |
| `kernel/lierda_api/` | 检查范围内未发现C实现；Makefile主要增加公共头文件搜索路径，底包包含多种`libliot_*.a` | 不能把复制头文件视作API移植完成；实际编写Zephyr后端及服务实现 |
| `kernel/ecapi/` | 提供EC平台/CMSIS相关声明 | 使用NCS提供的Zephyr/Nordic接口，不复制芯片头文件 |
| `driver/lcd/` | LCD头文件定义设备操作表和能力信息，GC9B72等设备提供具体实现 | 采用内部操作表分离公共API与具体器件 |
| `driver/tp/` | 接入BL6178、FT6336、CST816D及AXS5106；Makefile同时包含多套驱动及升级源码 | 首版只启用BL6178运行态驱动，其他器件按需求增加 |
| `precfg/` | INI生成`pin.c`和`defaultini.h`，再组成资源表和配置段 | 引脚由设备树、功能由Kconfig、运行参数由服务管理 |
| `thirdparty/` | 按开关编译LVGL、cJSON、FreeRTOS、lwIP、mbedTLS等 | 第三方按需引入；NCS已有RTOS/协议栈不重复移植 |
| `ota/`、`secboot/` | 当前Makefile主要承担OTA产物生成及应用签名 | 保留目录，未来按NCS升级/引导体系单独设计 |
| `presetfile/` | 制作内置/外置LittleFS镜像并加入固件包 | 有外部资源需求时再设计分区、镜像生成与更新策略 |
| `tts/` | 选择语音资源和预编译库并加入固件包 | 首版不实现，不默认兼容Cat.1语音库 |

### 2.1 参考LCD接口的可借鉴点

`liot_lcd.h`的`liot_lcd_Device_t`组合操作表和设备信息；`liot_gc9b72_dev`提供初始化、窗口设置、矩形写入、填色、显示开关和休眠等能力，设备信息明确为ID `0x9B72`、360×360、RGB565、QSPI。

这支持“应用面对稳定显示API，具体器件负责寄存器协议”的设计。但参考公共头文件也暴露了EC端口号、引脚及SPI/I²C配置，新接口应把这些平台信息留在内部。

参考头文件的`RED`/`BLUE`数值约定与常见RGB565命名不同，不能直接沿用宏名假定字节顺序。本项目需要明确区分数值颜色、RAM存储和线上字节顺序。

### 2.2 参考触摸代码的边界

`liot_tp.h`的操作表包含初始化、读点、复位、休眠、固件更新等接口。BL6178目录同时存在运行态读取和启动/升级实现；`Tp_ts.c`的`ctp_bl_ts_init()`含编译条件控制的自动升级路径及硬编码硬件配置。

因此，不能整体复制BL6178目录后直接调用全部初始化入口。首版只迁移当前工程的运行态采样、解析、INT调度与错误恢复，不接入擦写Flash流程。

## 3. 新组件分层与依赖方向

```text
产品应用 app / 独立demo
       │
       ├──────── 项目LVGL适配（显示flush、输入read）
       │                         │
       └────────────── OpenSDK公共API
                                 │
                       服务状态 / 内部器件操作表
                                 │
                         GC9B72 / BL6178协议
                                 │
                    Zephyr平台适配（总线、GPIO、PWM、OS）
                                 │
                      外部NCS / Zephyr及板级设备树
```

分层规则：

- 应用调用`lierda_api` 下各模块的公共头文件，图形页面可以使用LVGL；业务不访问SDK内部设备结构或原始总线。
- 公共API负责契约、参数、状态及错误；器件驱动负责协议；平台适配负责Zephyr设备调用。
- Zephyr启动流程仍由NCS负责。SDK不复制`appram.c`、`app.ld`或Cat.1应用头，不重新初始化系统内存和调度器。
- 首版按编译配置静态选择设备操作表，不引入动态插件注册、自动扫描和多设备管理框架。
- 不建立一套重复覆盖全部Zephyr能力的通用HAL。只为当前组件真实使用的操作建立内部适配接口。

## 4. 计划文件及职责

路径相对`open_sdk/`。在既有目录骨架内逐步创建；新增文件列表不要求一次性实现。

| 计划位置/文件 | 具体职责 |
| --- | --- |
| `component/CMakeLists.txt`、`component/Kconfig` | 组件构建和配置入口，根据选择纳入明确源码 |
| `component/kernel/CMakeLists.txt`、`Kconfig` | 系统核心、公共API和Zephyr后端的构建选择 |
| `component/kernel/core/main.c` | 唯一Zephyr `main()`；按所选app/demo启动策略调用SDK和用户入口 |
| `component/kernel/core/sdk.c` | 管理初始化、组件能力与状态，汇总失败原因；不创建页面 |
| `component/kernel/include/sdk_device_ops.h` | 内部显示/触摸操作表及上下文声明，仅保留实际支持的能力 |
| `component/kernel/include/sdk_port.h` | 内部OS之外的硬件传输契约：显示命令/像素传输、触摸I²C、复位、背光等 |
| `component/kernel/lierda_api/liot_sdk/sdk.h`（规划） | SDK版本、初始化和组件状态查询 |
| 同目录`sdk_types.h`、`sdk_error.h` | 固定宽度基础类型、统一返回规则及公共状态类型 |
| 同目录`sdk_os.h`、`sdk_log.h` | 必要的延时/单调时钟/同步与日志契约，不暴露Zephyr结构体 |
| `component/kernel/lierda_api/liot_lcd/liot_lcd.h` | 已实现设备表、配置、句柄、显示尺寸、矩形 RGB565、填色、背光 API |
| 同目录`sdk_touch.h` | DOWN/MOVE/UP事件、坐标、状态快照及诊断字段 |
| `component/kernel/lierda_api/liot_time/watch_clock.h` | 已实现手动本地日期时间、有效性及设置/读取 API |
| `component/kernel/lierda_api/liot_lcd/liot_lcd.c` | 已实现区域及设备状态校验、串行分发和已应用亮度状态 |
| 同目录`sdk_touch.c` | 发布采样结果、维护输入状态和事件序号，提供唯一消费接口 |
| `component/kernel/lierda_api/liot_time/watch_clock.c` | 已实现日期校验、闰年/日历计算、基于单调时钟的软件走时 |
| `component/kernel/port/zephyr/sdk_os.c`、`sdk_log.c` | OS和日志的Zephyr实现 |
| `component/kernel/port/zephyr/liot_lcd_port.c` | 已实现 sQSPI 事务、GPIO/PWM、PM 及 64MHz 后端，不含面板初始化表 |
| 同目录`sdk_port_touch.c` | 封装触摸I²C、复位与INT接入，不解析触摸坐标 |
| `component/driver/lcd/inc/liot_lcdDev.h`、`src/liot_lcdDev_GC9B72.c` | 已实现面板初始化表、窗口、像素协议及设备操作表；公共 API 已采用 `kernel/lierda_api/liot_lcd`，Zephyr 后端为 `kernel/port/zephyr/liot_lcd_port.c`，详见 [LCD 接口](LCD_DEVICE_API.md) |
| `component/driver/tp/bl6178/bl6178.h/.c` | 芯片帧协议、有效性判断与运行态采样逻辑；不依赖LVGL |
| `component/driver/`及子目录的`CMakeLists.txt`、`Kconfig` | 器件选择与构建依赖；只链接所选器件 |
| `component/precfg/inc/sdk_config.h`、`src/sdk_config.c` | 在确有公共默认值/跨字段校验需求时建立；不强制预建空实现 |
| `component/thirdparty/lvgl/` | 现有外挂LVGL源码的目标位置，迁移时保留来源、版本和许可文件 |
| `examples/nrf54LM20B/demo/dzbj/src/lvgl_port/sdk_lvgl.h` | 项目图形适配入口 |
| `examples/nrf54LM20B/demo/dzbj/src/lvgl_port/sdk_lvgl.c` | 显示/输入注册、绘图缓冲区、flush/read回调和UI线程边界 |
| 同目录`lv_conf.h`、`generated/`、`watch_earth_2015/` | 项目LVGL配置、生成资源及表盘实现 |
| `examples/nrf54LM20B/demo/dzbj/src/user_main.c`、`src/user_main.h` | 产品启动、固定开机图、主页与应用生命周期 |
| `examples/nrf54LM20B/demo/dzbj/src/ui/` | 页面逻辑及事件处理，不操作原始总线 |
| `examples/nrf54LM20B/demo/dzbj/demo/src/sqspi_test/` | 独立底层测试；独占显示外设，不同时启用图形业务链路 |

`basePkg`本阶段不加入NCS原始文件；`tools`不加入工具链。`ota`、`secboot`、`presetfile`、`tts`继续预留。

## 5. 公共接口契约

下面是接口级设计，实际声明在每个模块实施前确认。

### 5.1 返回值与状态

- 普通操作返回整数：0成功，负值失败；输出数据通过明确的输出参数返回。采用与现有Zephyr错误值兼容的规则，避免把负错误转为无符号数。
- 常见错误覆盖参数错误、未就绪、不支持、忙、超时和I/O错误。公共文档明确列出各接口可能返回的错误，日志保留底层原因。
- 每个组件区分DISABLED、INITIALIZING、READY、FAILED，并保存最近初始化错误。SDK整体允许部分就绪；应用明确判定必需组件是否成功，不能用单个“init complete”掩盖触摸失败。
- 重复初始化READY组件应可安全返回成功；初始化过程中重入返回忙。初始化失败需清理已注册中断/工作项等资源，再允许显式重试。

### 5.2 显示

- 第一版单显示设备，公共接口不暴露器件句柄；内部操作表保留context以便测试和未来扩展。
- 矩形以`x, y, width, height`表达，像素原点为左上；区域不允许越界。实现用安全顺序校验加法和乘法，避免计算像素数时溢出。
- RGB565数值约定：红`0xF800`、绿`0x07E0`、蓝`0x001F`。公共写接口输入为连续的`uint16_t`数值数组，并显式给出像素数；线上字节顺序转换只有一个责任位置。
- 第一版写入为同步操作：成功返回时传输已结束，调用方可复用输入缓冲。底层需满足DMA可访问性和对齐要求，不能假定任意调用方内存都可直接用于DMA。
- 窗口设置至像素传输构成完整临界区，不能被另一个显示请求穿插。背光值范围0～100，读取值表示最后成功应用的占空比，不代表测得的亮度。
- 保留现有分块传输、40行绘图缓冲和已验证的32MHz基线；分层迁移阶段不同时调整显示时序。

### 5.3 触摸

- 第一版单触点，事件包含DOWN/MOVE/UP、有效坐标、单调时间戳及序号；坐标域为当前逻辑屏幕的0～359。
- 原始字节、解析坐标、方向映射和交给UI的坐标需要可区分。映射只在一层执行；没有硬件证据时不引入分区补偿或自动校准。
- 无点帧、`FF`占位、非法事件和越界坐标不能成为有效按下。异常输入更新诊断计数；已按下时的错误取消行为沿用当前实现，不能残留永久按压。
- ISR只记录/调度工作，不执行I²C、休眠或操作LVGL。工作线程采样，UI线程读取结果。
- 延续现有`-5`错误的延迟重试，最多2次、间隔10ms；重试不在UI回调内同步阻塞，不持有显示锁等待触摸恢复。
- 事件存储采用有界容量，具体深度按实测确定。优先合并MOVE；容量不足时发布一致的取消/释放状态，避免留下按下状态。LVGL和独立测试只能选择一个事件消费者；诊断可读取不消费的状态快照。
- 本阶段不提供触摸Flash写入入口。未来固件更新必须独立设计，并核对IC、面板参数和可恢复方案。

### 5.4 时间、OS及日志

- 日期时间为手动设置的本地软件时间，未设置前明确无效；使用单调经过时间走时，只有一份时钟状态。日期范围、时区和未来RTC接入另外记录，不默认做UTC+8转换。
- OS适配首版只实现实际需要的毫秒延时、单调时钟和同步原语；不直接照搬参考API的任务优先级和动态内存模型。涉及多线程的时钟及组件状态读写要同步。
- 日志区分初始化、状态变化、恢复和诊断。MOVE/原始帧日志限频，不逐像素打印。参考EC718日志参数限制不自动成为Zephyr限制。

## 6. 初始化、线程与失败降级

建议启动顺序：Zephyr启动 → SDK基础状态 → 显示初始化 → 应用初始化LVGL并显示开机图 → 启动触摸采样 → 开机图到时进入主页。

显示、触摸初始化可分开请求；产品应用以显示为必需项，触摸失败时保留显示及明确诊断。独立sQSPI模式只初始化自身所需资源，不先走完整显示/输入初始化链。

为避免迁移引入行为变化，第一步先保持现有启动顺序；之后再独立验证上述流程。未完成的升级/校验不得拖住UI线程，也不得触发自动器件固件擦写。

LVGL由单一UI线程管理。图形适配的同步flush在传输结束后调用完成通知；即使传输失败，也须正确结束本次LVGL缓冲占用并记录错误。后续引入异步传输时需另行定义缓冲所有权、完成回调和失败恢复，不能仅修改一个sync开关。

服务锁、总线锁和UI线程边界分别明确；不持有触摸状态锁执行总线读取，不持有组件全局锁执行长期等待。

## 7. 构建和配置设计

### 7.1 CMake接入

继续以`examples/nrf54LM20B/demo/dzbj/CMakeLists.txt`作为Zephyr应用入口。其定位仓库根目录后接入`component/CMakeLists.txt`；组件不另行调用`find_package(Zephyr)`建立第二个应用。

各组件通过明确的库/源码清单接入Zephyr构建；公共头文件路径与内部头文件路径分开配置，应用只获得公开API。迁移后的自有组件不递归扫描整个目录。第三方库可保留其受控源码选择方式。

只有一个Zephyr `main()`和一个选中的用户入口。迁入`component/kernel/core/main.c`后，必须同时移除旧`src/main.c`的构建引用。各模块迁移都遵守“新实现接入、旧引用退出”，不能靠同名符号碰巧不冲突。

### 7.2 Kconfig接入

应用Kconfig在`source "Kconfig.zephyr"`之外显式接入组件Kconfig。Zephyr功能依赖以当前NCS实际符号为准；未知依赖不使用`select`强行打开。

| 拟定配置 | 用途与约束 |
| --- | --- |
| `OPENSDK` | SDK总入口，独立底层测试按需求选择 |
| `OPENSDK_DISPLAY`、`OPENSDK_LCD_GC9B72` | 显示服务及具体器件；需启用当前MSPI/GPIO/PWM后端 |
| `OPENSDK_TOUCH`、`OPENSDK_TP_BL6178` | 触摸服务及具体器件；需I²C/GPIO后端 |
| `OPENSDK_TIME` | 手动软件日期时间 |
| `OPENSDK_LVGL_ADAPTER` | 项目图形适配，需要显示；触摸允许关闭 |
| `OPENSDK_TOUCH_DIAGNOSTICS` | 可选原始帧/统计诊断，不改变协议 |

首轮优先保留已有`APP_*`配置行为，逐个迁移并记录新旧关系。使用choice或明确互斥条件选择app/demo，不能同时初始化同一显示外设。

### 7.3 板级配置与第三方

- 当前overlay继续提供总线、引脚、PWM、设备实例等唯一硬件配置。`precfg`不再维护第二套INI引脚表。
- 外挂LVGL只编译一份，保持关闭Zephyr内置LVGL模块；版本以源码宏为准。检查发现本项目和参考库实际均为**8.3.10**，当前CMake注释中的8.3.9不能作为版本依据。
- 第三方迁移需保留许可与来源；不因目录变化顺便升级LVGL，不同时改变字体/图片和色深配置。
- 外部NCS/工具链继续通过`build.sh`的路径选择使用。今后记录精确NCS/Zephyr revision、完整manifest及工具链标识；本阶段不加入其原始文件。

## 8. 迁移步骤与验收门槛

| 阶段 | 具体开发内容 | 完成条件 |
| --- | --- | --- |
| 0：基线 | 记录配置、编译产物及显示/触摸实机状态；核对外部SDK和工具链 | 现有配置可干净构建，待验证硬件问题明确记录 |
| 1：系统骨架 | 接入组件构建、公共类型、错误码、日志、最小OS和组件状态 | 当前应用仍可编译运行；入口未重复，关闭组件无悬空引用 |
| 2：显示拆分 | 迁移总线适配、GC9B72协议及显示API，剥离LVGL依赖 | 无LVGL的填色/区域测试及LVGL局部刷新均通过；32MHz保持不变 |
| 3：图形适配 | 绘图缓冲与flush/read注册移到项目适配层 | 开机图/主页正常，缓冲可释放；显示错误不使UI永久等待 |
| 4：触摸拆分 | 保留当前运行态协议及错误恢复，建立状态/事件公共接口 | 不触摸/按下/移动/松手及I²C失败路径可验证；硬件未恢复则明确标记阻塞，不能宣称触摸验收通过 |
| 5：时间与应用 | 整合单份软件时钟，迁移app/demo入口和资源位置 | 手动设置、跨日/闰年、主页切换和独立sQSPI模式通过 |
| 6：收口 | 清除旧构建引用，补充API和扩展说明、依赖基线记录 | 目录与文档一致，公共头文件无Zephyr/LVGL泄漏，产物和依赖不误入Git |

每阶段单独提交，提交说明包含变化、验证和未完成项；不在一个提交中同时改变架构、总线频率、触摸解析及器件固件。

## 9. 验证方案

- **主机构件测试**：保留并适配现有显示/UI测试；新增测试只覆盖有价值的边界，如矩形溢出、颜色字节顺序、传输错误、坏帧、释放丢失和日期跨界。
- **构建组合**：默认图形应用、无触摸图形应用、独立sQSPI测试分别干净构建。只配置打开/关闭不等于完成实际模式验收。
- **硬件验收**：固定开机图、主页时间、亮度、纯色及局部区域刷新；触摸使用可靠排线验证中心/周边点位、连续移动、松手及故障恢复。
- **性能验收**：对照迁移前同一配置记录Flash/RAM、刷新与触摸响应；已记录编译基线为Flash 755072字节、RAM 367096字节，不能把内存变化全部归因于分层。
- **错误处理**：显示写失败、I²C超时/短暂EIO、无效帧应有明确状态与限频日志，不能通过屏蔽错误或坐标钳位实现“通过”。

当前用户已确认触点漂移曾由排线引起；固件更新后完全不可用的原因尚未确认。架构迁移不构成触摸固件恢复方案，不能用主机测试或编译成功替代该项实机确认。

## 10. 后续增加组件的步骤

1. 确定业务需求及验收条件，再判断是新增器件驱动、公共服务还是项目应用；优先复用NCS已有能力。
2. 给公共接口写清单位、错误、时序、线程、生命周期和数据所有权；仅内部使用的总线操作不增加公开API。
3. 在现有组件目录建立源码、内部声明、CMake/Kconfig；通过操作表提供设备差异，不把型号判断散落到应用层。
4. 硬件资源通过overlay描述，功能通过Kconfig选择；关闭功能时同时去掉代码和资源依赖。
5. 建立最小独立demo与必要测试，再接入产品应用；有价值的通用能力留在component，页面和业务留在app。
6. 文档记录新器件限制、依赖版本和验证结果；不修改NCS原始树来隐藏自有组件代码。

## 11. 设计决策与当前文件状态

- 采用`component`单数目录，与当前工作区保持一致；参考工程的`components`为原名。
- 不承诺与原`liot_*`API源码或二进制兼容；如未来确有复用上层代码需求，再单独设计兼容层。
- `component/precfg`保持轻量，不复制EC平台资源段、自动拨号及蜂窝配置。
- `component/thirdparty/lvgl`是源码目标位置；图形适配仍放项目`src/lvgl_port`，与既定目录方案一致。以后多产品复用再评估提取，不提前引入另一套目录。
- 检查时已有用户新增的`component/basePkg/ncs/toolchain/.gitkeep`；本次未移动、删除或修改。正式工具链预留位置仍以`tools/toolchain/`及现有构建脚本为准，另一路径尚未接入。
- 设计阶段最初只新增本文及README入口；当前首轮代码归位与编译接入已实施，具体完成范围见组件迁移记录。未调整忽略规则，当前变更统一记录在`open_sdk`分支。

## 12. 参考源码索引

以下路径相对参考SDK根目录，可用于后续核对实现，不能视为本项目已有实现。

| 参考文件 | 核对内容 |
| --- | --- |
| `components/Makefile` | 组件选择与组织关系 |
| `components/basePkg/Makefile` | MODEMPKG选择、静态库、内存布局和固件组合 |
| `components/kernel/Makefile`、`core/main.c`、`core/appram.c` | 平台入口及内存初始化差异 |
| `components/kernel/lierda_api/Makefile` | API头文件接入方式 |
| `components/kernel/lierda_api/liot_lcd/liot_lcd.h` | 显示操作表、设备信息、颜色和平台配置 |
| `components/driver/lcd/inc/liot_lcdDev.h` | 器件与平台传输间的薄适配 |
| `components/driver/lcd/src/liot_lcdDev_GC9B72.c` | 具体GC9B72初始化和窗口/像素协议 |
| `components/kernel/lierda_api/liot_tp/liot_tp.h` | 触摸操作表、状态和升级接口 |
| `components/driver/tp/Makefile`、`bl6178/liot_tpDev_BL6178.c`、`bl6178/Tp_ts.c` | 实际编入内容、运行态读取和条件升级路径 |
| `components/precfg/Makefile`、`src/driveio.c`、`src/defconfig.c` | INI生成和平台配置段 |
| `components/thirdparty/lvgl/Makefile` | LVGL版本、源码选择和移植文件排除 |
| `components/ota/Makefile`、`secboot/Makefile`、`presetfile/Makefile`、`tts/Makefile` | 产物打包与平台耦合 |

既有目录规划见[OPENSDK_FRAMEWORK.md](../examples/nrf54LM20B/demo/dzbj/docs/OPENSDK_FRAMEWORK.md)，当前构建入口见[项目README](../examples/nrf54LM20B/demo/dzbj/README.rst)。本文补充组件内部开发契约和实施顺序；未来实施改变目录时，两份文档同步更新。
