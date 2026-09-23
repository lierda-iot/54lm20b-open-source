#!/bin/bash
source /home/rogen/zephyrproject/.venv/bin/activate
export ZEPHYR_BASE=/home/rogen/ncs/v3.4.0/zephyr
export ZEPHYR_SDK_INSTALL_DIR=/home/rogen/ncs/toolchains/fbf7391cab/opt/zephyr-sdk
export PATH=/home/rogen/ncs/toolchains/fbf7391cab/opt/bin:/home/rogen/ncs/toolchains/fbf7391cab/usr/bin:/home/rogen/ncs/toolchains/fbf7391cab/usr/local/bin:$PATH
cd /home/rogen/zephyrproject/dzbj_demo
west build -b nrf54lm20dk/nrf54lm20b/cpuapp --pristine 2>&1 | /usr/bin/tail -30