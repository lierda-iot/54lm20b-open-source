#!/bin/bash
set -euo pipefail

PROJECT_DIR="${APP_SOURCE_DIR:-$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)}"
PROJECT_DIR="$(cd -- "$PROJECT_DIR" && pwd)"
OPENSDK_ROOT="$(cd -- "$PROJECT_DIR/../../../.." && pwd)"
source "$OPENSDK_ROOT/tools/build/environment.sh"
BUILD_DIR="${BUILD_DIR:-$OPENSDK_ROOT/gccout/badge_audio_recorder/$NCS_VERSION/build}"
BOARD="${BOARD:-nrf54lm20dk/nrf54lm20b/cpuapp}"
export CCACHE_DIR="${CCACHE_DIR:-/tmp/badge_audio_recorder_ccache}"
OPENSDK_ZEPHYR_CACHE="${OPENSDK_ZEPHYR_CACHE:-/tmp/badge_audio_recorder_zephyr_cache}"
mkdir -p "$CCACHE_DIR" "$OPENSDK_ZEPHYR_CACHE" "$BUILD_DIR"
BUILD_DIR="$(cd -- "$BUILD_DIR" && pwd)"
OPENSDK_ZEPHYR_CACHE="$(cd -- "$OPENSDK_ZEPHYR_CACHE" && pwd)"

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
