# LCD 器件驱动接入

公共 LCD 服务通过器件操作表调用驱动，Zephyr 平台层负责 sQSPI、GPIO、PWM 和 runtime-PM。
板级应用负责选择器件对象和设备树接线。

## 驱动选择

在应用 Kconfig 中引入 `component/driver/lcd/Kconfig`，CMake 中加入该组件目录。
默认 `CONFIG_OPENSDK_LCD_DRIVER_GC9B72=y`，沿用 360×360 GC9B72 驱动。
选择 `CONFIG_OPENSDK_LCD_DRIVER_CO5300=y` 时，只链接 CO5300 器件实现。

板级源码必须选择与构建配置一致的对象：

```c
LIOT_ADD_DISPLAY(liot_co5300_dev);
/* 配置片段，其余字段按目标硬件填写。 */
const liot_lcd_config_t config = {
    .lcdDev = &liot_co5300_dev,
    .interface = {
        .type = LIOT_LCD_INTERFACE_QSPI,
        .qspi = {.speed = 8000000, .command_speed = 8000000, .sync = true},
        .blk = {.type = LIOT_LCD_NO_BACKLIGHT, .initial_level = 0},
        .rst = {.assert_ms = 100, .release_ms = 120},
    },
};
```

CO5300 当前配置对应 AM173Q466466FLS 模组：466×466、RGB565、X 偏移 6、Y 偏移 0，
使用 16 行缓冲分块传输，支持脏矩形、源数据行跨度及 RGB565 字节序转换。
初始亮度设为 0 可先清屏，再调用 `liot_lcd_set_brightness(handle, percent)` 设置 0～100% 亮度。
此模组配置不能直接视为适配了所有 CO5300 面板。

GC9B72 的转换/发送缓冲由 `CONFIG_OPENSDK_LCD_GC9B72_CHUNK_LINES` 控制，范围 1～80 行，
默认保持 40 行；每行占 720 字节 RAM。`e_badge` 使用 80 行以减少刷新时的分块间隙，
其他应用无需修改。该选项不会改变面板分辨率，也不提供 TE 扫描同步。

## 亮度分发

器件操作表新增可选 `set_brightness` 回调。CO5300 通过 DCS 0x51 设置亮度，
公共服务在 API 锁和 runtime-PM 引用范围内调用；错误返回时不更新缓存亮度。
未提供该回调的器件继续走平台 PWM 路径，包括现有 GC9B72。
初始化和关闭也通过同一分发路径设置亮度。

引脚仍由平台层读取：`sqspi`、`pwm21` 和 `lcd-rst` 必须在设备树中有对应定义。
当前平台会获取 `pwm21` 的设备对象，即使 AMOLED 不使用 PWM 调光也须保留该节点定义。

## 来源与验证

CO5300 模组初始化配置沿用 open_sdk 分支 `f4876b3` 的实现；其来源为
[OSPTEK AM173Q466466FLS 示例](https://github.com/osptek/display-amoled-1.73inch-466x466)
中的 `examples/esp32s3-idf5-co5300-qspi-lvgl-adapter-lvgl8/main/co5300_init_cmds.h`，
原标注许可为 CC BY 4.0，本地保留来源注释及窗口、偏移和亮度适配说明。
驱动选择配置来自 `9719d6d`；迁移保留 develop 布局，未恢复已删除的 DK 例程和测试目录。

本次使用独立验证工程完成 NCS v3.4.0 / nrf54lm20dk/nrf54lm20b/cpuapp 的
CO5300+CST820 和默认 GC9B72 两种配置编译。
主机验证覆盖公共 API 的 PWM/命令调光分发、锁和 PM、错误回滚，以及 CO5300 的
初始化、窗口偏移、分块传输、行跨度、字节序、边界检查和亮度命令。
未烧录硬件，显示效果、供电、引脚波形及亮度仍需在目标模组上确认。
BADGE 例程仍使用自身 GC9B72 接线；其旧 UI/脚本路径依赖不属于此次驱动迁移。
