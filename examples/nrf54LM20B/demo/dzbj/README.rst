dzbj 手表例程
==============

本目录只承载手表应用。硬件驱动、LCD 公共接口、LVGL 核心由仓库 component 提供。

目录职责
--------

* src/user_main.c：启动显示、触摸、开机图片和主界面，处理 LVGL 定时任务。
* src/lcd_board.c：本应用选择屏幕型号，配置频率、复位和初始背光。
* 头文件与对应源码放在一起：src/user_main.h、src/lcd_board.h、src/lvgl_port/sdk_lvgl.h；UI 头文件保留在 src/ui/。
* src/lvgl_port/：LVGL 显示、触摸适配和 lv_conf.h。
* src/ui/trial_ui.c：当前手表主页、设置和触摸诊断页面。
* src/ui/image_menu.c：参考工程图片菜单，负责图片选择、左右切换和返回主页。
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
图片和字体由 CMake 明确选择，当前模式编译开机图片和五张菜单图片，菜单优先使用已有的 4 位索引资源，避免全部原始图片超出内部 Flash。
GUI Guider 导出的 .mk/Python/MicroPython 等资料保留供查阅，不作为当前构建入口。

独立测试
--------

sQSPI 硬件测试已拆到同级 ``../sqspi``，通过其 build.sh/download.sh 或根目录 ``make sqspi`` 使用。
本目录不再设置 CONFIG_APP_SQSPI_TEST，不再包含另一套 demo 入口。

电脑端验证已移出本应用：LCD 公共接口和传输验证位于 ``component/driver/lcd/tests``；
手表界面验证位于仓库 ``tests/dzbj/trial_ui``。根目录 ``make test`` 仍可执行这些验证。

图片菜单（2026-10-21）
----------------------

默认配置 ``CONFIG_APP_LVGL_TRIAL=y``：上电显示开机图后进入手表主页，点击 ``Menu`` 进入参考工程图片菜单。
支持电子吧唧、姿态检测、工资计算器、定位应用和 MP3 播放器五页；
点击 ``Prev``/``Next`` 或左右滑动循环切换，点击 ``Home`` 返回手表主页。
菜单复用同一画面对象，重复切换不会反复创建页面，也未新增全屏绘图缓冲。

这一版接入图片显示和导航。相册同步、传感器姿态、工资计算、定位和音乐播放的业务尚未移植，点击图片本身不会启动这些功能。
深色十字图是体态检测执行页，资源保留，不参与菜单轮播。手动时间、触摸诊断和背光设置仍通过主页入口使用。

自动推入播放（当前默认）
----------------------

触摸修复期间，默认上电显示开机图后直接进入图片自动播放，不初始化触摸芯片，也不显示菜单按钮。
新图从右侧进入，同时将旧图向左推出，五张图循环播放；使用两个 LVGL 图片控件引用静态资源，不分配两张全屏像素缓冲。

在 prj.conf 中调整::

    CONFIG_APP_IMAGE_MENU_AUTOPLAY=y
    CONFIG_APP_IMAGE_MENU_INTERVAL_MS=3000
    CONFIG_APP_IMAGE_MENU_TRANSITION_MS=500

默认每 3 秒启动一次切换，推入动画持续 500 毫秒，使用缓入缓出。
设 ``CONFIG_APP_IMAGE_MENU_AUTOPLAY=n`` 后恢复开机进入手表主页、初始化触摸和手动 Menu 导航。
