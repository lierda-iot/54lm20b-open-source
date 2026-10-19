#!/bin/bash
set -euo pipefail
PROJECT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
OPENSDK_ROOT="$(cd -- "$PROJECT_DIR/../../../.." && pwd)"
source "$OPENSDK_ROOT/tools/build/environment.sh"
BOARD="${BOARD:-nrf54l15dk/nrf54l15/cpuapp}"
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
variant=build
for argument in "${cmake_args[@]}"; do
    case "$argument" in
        -DFILE_SUFFIX=release|-DFILE_SUFFIX:STRING=release) variant=release ;;
    esac
done
BUILD_DIR="${BUILD_DIR:-$OPENSDK_ROOT/gccout/demo_aliro/$NCS_VERSION/$variant}"
mkdir -p "$BUILD_DIR"
BUILD_DIR="$(cd -- "$BUILD_DIR" && pwd)"
export CCACHE_DIR="${CCACHE_DIR:-/tmp/opensdk_aliro_ccache}"
mkdir -p "$CCACHE_DIR"
configure_args=()
if [[ ! -f "$BUILD_DIR/CMakeCache.txt" ]]; then
    configure_args+=("-DUSER_CACHE_DIR=${OPENSDK_ZEPHYR_CACHE:-/tmp/opensdk_aliro_zephyr_cache}")
fi
configure_args+=("${cmake_args[@]}")
if (( ${#configure_args[@]} )); then
    configure_args=(-- "${configure_args[@]}")
fi
echo "Project: $PROJECT_DIR"
echo "Board: $BOARD"
echo "Build: $BUILD_DIR (sysbuild)"
cd "$NCS_BASE"
west build --sysbuild -s "$PROJECT_DIR" -d "$BUILD_DIR" -b "$BOARD" \
    --pristine="$PRISTINE" "${west_args[@]}" "${configure_args[@]}" 2>&1 | tee "$BUILD_DIR.log"
