dzbj 手表例程
==============

本目录只承载手表应用。硬件驱动、LCD 公共接口、LVGL 核心由仓库 component 提供。

目录职责
--------

* src/user_main.c：启动显示、触摸、开机图片和主界面，处理 LVGL 定时任务。
* src/lcd_board.c：本应用选择屏幕型号，配置频率、复位和初始背光。
* inc/：应用头文件。
* src/lvgl_port/：LVGL 显示、触摸适配和 lv_conf.h。
* src/ui/trial_ui.c：当前手表主页、设置和触摸诊断页面。
* src/ui/generated/、src/ui/watch_earth_2015/：保留的旧 GUI 实现。
* assets/：图片、字体和旧生成器资源；当前开机图为 assets/generated/images/_watch_360x360.c。
* boards/：nRF54LM20 DK 设备树 overlay。
* docs/：调试文档、图片和历史资料；project_memory.md 保留项目调试记录。

构建与烧录
----------

在本目录执行::

    ./build.sh
    ./download.sh

默认增量编译，需要干净编译时使用 ``./build.sh -p always``。
默认产物仍位于 ``gccout/demo_dzbj/v3.4.0/build``，未改变输出目录。

``CONFIG_APP_LVGL_TRIAL=y`` 使用当前手表界面；设为 n 可选择保留的旧 GUI。
图片和字体由 CMake 明确选择，当前模式只编译实际使用的开机图片。
GUI Guider 导出的 .mk/Python/MicroPython 等资料保留供查阅，不作为当前构建入口。

独立测试
--------

sQSPI 硬件测试已拆到同级 ``../sqspi``，通过其 build.sh/download.sh 或根目录 ``make sqspi`` 使用。
本目录不再设置 CONFIG_APP_SQSPI_TEST，不再包含另一套 demo 入口。

电脑端验证已移出本应用：LCD 公共接口和传输验证位于 ``component/driver/lcd/tests``；
手表界面验证位于仓库 ``tests/dzbj/trial_ui``。根目录 ``make test`` 仍可执行这些验证。
