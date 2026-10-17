demo_dzbj — nRF54LM20B / Zephyr
================================

本项目位于 ``open_sdk/examples/nrf54LM20B/demo/demo_dzbj``，与公共组件由OpenSDK根仓库统一管理。

当前代码位置
------------

* GC9B72：``component/driver/lcd/``。
* BL6178：``component/driver/tp/bl6178/``。
* 第三方LVGL 8.3.10：``component/thirdparty/lvgl/``。
* 软件时钟：``component/kernel/opensdk_api/src/watch_clock.c``；接口为 ``opensdk/watch_clock.h``。
* 唯一Zephyr入口：``component/kernel/core/main.c``。
* 产品入口：项目 ``app/src/user_main.c``；页面在 ``app/src/ui/``。
* 独立sQSPI入口及测试：项目 ``demo/src/``，接口在 ``demo/inc/``。
* LVGL注册/回调：项目 ``driver/src/lvgl/sdk_lvgl_display.c`` 和 ``sdk_lvgl_touch.c``。
* LVGL配置和资源：项目 ``driver/src/lvgl/lv_conf.h``、``generated/``、``watch_earth_2015/``。

以上component路径相对OpenSDK根目录。板级overlay仍在项目 ``boards/``。
统一SDK公共API、初始化状态管理及独立Zephyr HAL尚未全部实现；本轮保持已有协议与启动行为。

构建与验证
----------

在OpenSDK根目录执行::

    make build    # 当前LVGL手表应用
    make sqspi    # 独立sQSPI硬件测试
    make test     # 主机显示/UI回归

也可从任意目录使用本项目 ``build.sh`` 的绝对路径。默认增量编译；
手动清理后全量编译使用 ``./build.sh -p always`` 或 ``make build PRISTINE=always``。
首次构建无需额外参数；切换板型、SDK/工具链或移动工程路径后建议全量编译一次。
默认应用产物为 ``open_sdk/gccout/demo_dzbj/v3.4.0/build/zephyr/zephyr.hex``，
独立sQSPI产物为 ``open_sdk/gccout/demo_dzbj/v3.4.0/sqspi/zephyr/zephyr.hex``。
对应完整日志为 ``build.log`` 和 ``sqspi.log``，位于 ``v3.4.0/`` 下。
编译输出实时显示在终端并同步保存日志，Ninja阶段显示 ``[已完成步骤/总步骤 百分比]``。
CMake配置阶段直接显示配置日志；该百分比仅表示当前Ninja构建步骤进度。

脚本的 ``--`` 后参数传给CMake，例如::

    BUILD_DIR=/tmp/demo_dzbj_sqspi ./build.sh -- -DCONFIG_APP_SQSPI_TEST=y -DCONFIG_APP_LVGL_TRIAL=n

APP_*配置保留原语义；组件OPENSDK_*开关由当前应用模式推导。
GUI Guider的完整历史业务界面还依赖未迁入的业务头文件，当前支持并验收的是默认
``CONFIG_APP_LVGL_TRIAL=y`` 和独立sQSPI模式；保留的生成资源不代表整套历史页面已经移植。

烧录
----

在项目目录执行::

    ./download.sh                # 烧录已有手表应用产物
    ./download.sh --sqspi        # 烧录已有sQSPI测试产物
    ./download.sh --dry-run      # 只显示产物路径和命令，不访问硬件
    ./download.sh --diagnose     # 检查Python/runner并枚举设备，不烧录

也可从任意目录使用脚本绝对路径。脚本使用 ``west flash --no-rebuild``，
默认runner为 ``nrfutil``，不会重新编译；执行前应已生成相应构建产物。
脚本显式使用虚拟环境Python，SDK包只作为依赖回退，启用faulthandler便于定位原生崩溃。
可通过 ``BUILD_DIR`` 指定其他构建目录，通过 ``RUNNER=jlink`` 切换工具。
多调试器场景可指定设备::

    ./download.sh -- --dev-id 123456789

外部依赖
--------

NCS源码及工具链未复制。默认继续使用 ``~/ncs/v3.4.0``、
``~/ncs/toolchains/fbf7391cab`` 与 ``open_sdk/../.venv``。
如OpenSDK预留位置存在完整安装，脚本优先选择对应安装。
支持 ``NCS_BASE``、``TOOLCHAIN_BASE``、``VENV_DIR``、``BUILD_DIR``、
``NCS_VERSION``、``TOOLCHAIN_VERSION`` 和 ``BOARD`` 覆盖。

旧构建目录 ``gccout/dzbj_demo/pre_migration_build/`` 仅作历史对照，不用于当前烧录。
设计及迁移记录分别见根 ``docs/COMPONENT_DEVELOPMENT_DESIGN.md`` 和
``docs/COMPONENT_MIGRATION.md``。触摸硬件/固件的未决问题仍见 ``project_memory.md``。
