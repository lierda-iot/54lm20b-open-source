#!/bin/bash
# Sourced by OpenSDK tools; leaves the caller working directory unchanged.
OPENSDK_ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
NCS_VERSION="${NCS_VERSION:-v3.4.0}"
TOOLCHAIN_VERSION="${TOOLCHAIN_VERSION:-fbf7391cab}"
PRISTINE="${PRISTINE:-never}"
case "$PRISTINE" in
    never|always|auto) ;;
    *) echo "Invalid PRISTINE=$PRISTINE; use never, always or auto." >&2; exit 2 ;;
esac

# Prefer SDK/toolchain installations inside OpenSDK; reuse the existing
# installation until the reserved component directories are populated.
if [[ -z "${NCS_BASE:-}" ]]; then
    if [[ -f "$OPENSDK_ROOT/component/basePkg/ncs/$NCS_VERSION/nrf/west.yml" ]]; then
        NCS_BASE="$OPENSDK_ROOT/component/basePkg/ncs/$NCS_VERSION"
    else
        NCS_BASE="$HOME/ncs/$NCS_VERSION"
    fi
fi
if [[ -z "${TOOLCHAIN_BASE:-}" ]]; then
    if [[ -d "$OPENSDK_ROOT/tools/toolchain/$TOOLCHAIN_VERSION/opt/zephyr-sdk" ]]; then
        TOOLCHAIN_BASE="$OPENSDK_ROOT/tools/toolchain/$TOOLCHAIN_VERSION"
    else
        TOOLCHAIN_BASE="$HOME/ncs/toolchains/$TOOLCHAIN_VERSION"
    fi
fi
VENV_DIR="${VENV_DIR:-$OPENSDK_ROOT/../.venv}"

for required in "$VENV_DIR/bin/activate" "$NCS_BASE/nrf/west.yml" \
                "$NCS_BASE/zephyr/zephyr-env.sh" \
                "$TOOLCHAIN_BASE/opt/zephyr-sdk/sdk_version"; do
    if [[ ! -f "$required" ]]; then
        echo "Missing build dependency: $required" >&2
        echo "Set NCS_BASE, TOOLCHAIN_BASE or VENV_DIR to an existing installation." >&2
        exit 1
    fi
done
source "$VENV_DIR/bin/activate"
export ZEPHYR_BASE="$NCS_BASE/zephyr"
export ZEPHYR_SDK_INSTALL_DIR="$TOOLCHAIN_BASE/opt/zephyr-sdk"
export PATH="$TOOLCHAIN_BASE/opt/bin:$TOOLCHAIN_BASE/usr/bin:$TOOLCHAIN_BASE/usr/local/bin:$PATH"
export PYTHONPATH="$TOOLCHAIN_BASE/usr/local/lib/python3.12/site-packages${PYTHONPATH:+:$PYTHONPATH}"
export LD_LIBRARY_PATH="$TOOLCHAIN_BASE/usr/local/lib:$TOOLCHAIN_BASE/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export PYTHONUNBUFFERED=1
export NINJA_STATUS="${NINJA_STATUS:-[%f/%t %p] }"
