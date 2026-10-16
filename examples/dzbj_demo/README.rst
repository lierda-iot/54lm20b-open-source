dzbj_demo — nRF54LM20B / Zephyr
================================

工程位置为 ``open_sdk/examples/dzbj_demo``，原有 Git 历史随工程迁入。
本次仅完成工程迁移和构建路径适配，源码仍保留现有 ``src/``、
``lvgl/``、``generated/`` 等布局。SDK 分层拆分按
``docs/OPENSDK_FRAMEWORK.md`` 后续逐步实施。

编译
----

从任意目录调用工程构建脚本::

    /home/rogen/zephyrproject/open_sdk/examples/dzbj_demo/build.sh

或在工程目录执行::

    ./build.sh

默认目标板为 ``nrf54lm20dk/nrf54lm20b/cpuapp``，每次执行干净构建。
产物位于 ``open_sdk/gccout/dzbj_demo/v3.4.0/build/zephyr/``，
包括 ``zephyr.elf``、``zephyr.hex`` 和 ``zephyr.bin``。
完整日志为该构建目录同级的 ``build.log``。
旧构建目录已归档至 ``open_sdk/gccout/dzbj_demo/pre_migration_build/``，
其缓存包含迁移前路径，仅供对照，不应继续用于编译或作为新产物烧录。

依赖与版本选择
--------------

脚本优先使用 ``open_sdk/component/basePkg/ncs/<版本>/`` 下已安装的NCS，
以及 ``open_sdk/tools/toolchain/<标识>/`` 下的工具链。
预留目录尚未填充时，使用当前用户 ``~/ncs/`` 下的已有安装：
NCS ``v3.4.0``、工具链 ``fbf7391cab``。
Python虚拟环境默认使用 ``open_sdk/../.venv``。
本次没有复制或更新NCS、工具链或触摸芯片固件。

可通过环境变量显式指定依赖和输出位置::

    NCS_BASE=/path/to/ncs/workspace \
    TOOLCHAIN_BASE=/path/to/matching/toolchain \
    VENV_DIR=/path/to/venv \
    BUILD_DIR=/path/to/output/build \
    ./build.sh

还支持 ``NCS_VERSION``、``TOOLCHAIN_VERSION`` 和 ``BOARD``。
切换NCS时应同时指定匹配的工具链；自定义SDK提交或构建模式可用
不同的 ``BUILD_DIR`` 隔离产物。

当前应用
--------

``prj.conf`` 保持现有LVGL试用配置：固定开机图后进入手表主页，
包含手动日期时间设置及触摸交互。
显示和触摸接线、已验证条件及待排查问题见 ``project_memory.md``、
``DISPLAY_DEBUG.md`` 和 ``TOUCH_DEBUG.md``。
迁移后的编译通过不代表已完成新的上板验证。
