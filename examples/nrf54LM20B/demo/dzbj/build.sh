#!/bin/bash
set -euo pipefail

PROJECT_DIR="${APP_SOURCE_DIR:-$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)}"
PROJECT_DIR="$(cd -- "$PROJECT_DIR" && pwd)"
OPENSDK_ROOT="$(cd -- "$PROJECT_DIR/../../../.." && pwd)"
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
BUILD_DIR="${BUILD_DIR:-$OPENSDK_ROOT/gccout/demo_dzbj/$NCS_VERSION/build}"
BOARD="${BOARD:-nrf54lm20dk/nrf54lm20b/cpuapp}"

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
export CCACHE_DIR="${CCACHE_DIR:-/tmp/demo_dzbj_ccache}"
export PYTHONUNBUFFERED=1
export NINJA_STATUS="${NINJA_STATUS:-[%f/%t %p] }"
OPENSDK_ZEPHYR_CACHE="${OPENSDK_ZEPHYR_CACHE:-/tmp/demo_dzbj_zephyr_cache}"
mkdir -p "$CCACHE_DIR" "$OPENSDK_ZEPHYR_CACHE" "$BUILD_DIR"

# Run west inside the selected NCS workspace so manifest lookup is independent
# of the current directory. Reuse build outputs unless pristine is requested.
cd "$NCS_BASE"
echo "Project: $PROJECT_DIR"
echo "NCS: $NCS_BASE"
echo "Toolchain: $TOOLCHAIN_BASE"
echo "Build: $BUILD_DIR"
# Arguments before -- belong to west; arguments after -- go to CMake.
west_args=()
cmake_args=()
while (( $# )); do
    if [[ "$1" == -- ]]; then
        shift
        cmake_args=("$@")
        break
    fi
    west_args+=("$1")
    shift
done
# Avoid forcing CMake on every invocation; Ninja tracks configuration inputs.
# Set the shared cache directory on the first configuration only.
configure_args=()
if [[ ! -f "$BUILD_DIR/CMakeCache.txt" || "$PRISTINE" == always ]]; then
    configure_args+=("-DUSER_CACHE_DIR=$OPENSDK_ZEPHYR_CACHE")
fi
configure_args+=("${cmake_args[@]}")
if (( ${#configure_args[@]} )); then
    configure_args=(-- "${configure_args[@]}")
fi
west build --no-sysbuild -s "$PROJECT_DIR" -d "$BUILD_DIR" \
    -b "$BOARD" --pristine="$PRISTINE" "${west_args[@]}" "${configure_args[@]}" \
    2>&1 | tee "$BUILD_DIR.log"
