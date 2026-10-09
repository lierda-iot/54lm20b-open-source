#!/bin/bash
set -o pipefail
source /home/rogen/zephyrproject/.venv/bin/activate
export ZEPHYR_BASE=/home/rogen/ncs/v3.4.0/zephyr
export ZEPHYR_SDK_INSTALL_DIR=/home/rogen/ncs/toolchains/fbf7391cab/opt/zephyr-sdk
export PATH=/home/rogen/ncs/toolchains/fbf7391cab/opt/bin:/home/rogen/ncs/toolchains/fbf7391cab/usr/bin:/home/rogen/ncs/toolchains/fbf7391cab/usr/local/bin:$PATH
export PYTHONPATH=/home/rogen/ncs/toolchains/fbf7391cab/usr/local/lib/python3.12/site-packages${PYTHONPATH:+:$PYTHONPATH}
cd /home/rogen/zephyrproject/dzbj_demo
SQSPI_ZEPHYR_CACHE=/tmp/dzbj_demo_zephyr_cache
SQSPI_CCACHE_DIR=/tmp/dzbj_demo_ccache
mkdir -p "$SQSPI_ZEPHYR_CACHE"
mkdir -p "$SQSPI_CCACHE_DIR"
export CCACHE_DIR="$SQSPI_CCACHE_DIR"
west build --no-sysbuild -b nrf54lm20dk/nrf54lm20b/cpuapp --pristine -- \
    -DUSER_CACHE_DIR="$SQSPI_ZEPHYR_CACHE" 2>&1 | /usr/bin/tail -30
