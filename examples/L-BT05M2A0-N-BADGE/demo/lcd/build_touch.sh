#!/bin/bash
set -euo pipefail
APP_SOURCE_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
OPENSDK_ROOT="$(cd -- "$APP_SOURCE_DIR/../../../.." && pwd)"
export BUILD_DIR="${BUILD_DIR:-$OPENSDK_ROOT/gccout/demo_badge_lcd/${NCS_VERSION:-v3.4.0}/touch}"
west_args=()
cmake_args=()
while (( $# )); do
    if [[ "$1" == -- ]]; then shift; cmake_args=("$@"); break; fi
    west_args+=("$1"); shift
done
exec "$APP_SOURCE_DIR/build.sh" "${west_args[@]}" -- \
    -DEXTRA_CONF_FILE="$APP_SOURCE_DIR/touch.conf" \
    -DEXTRA_DTC_OVERLAY_FILE= \
    "${cmake_args[@]}"
