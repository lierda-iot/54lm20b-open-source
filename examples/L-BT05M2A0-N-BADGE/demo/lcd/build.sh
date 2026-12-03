#!/bin/bash
set -euo pipefail
APP_SOURCE_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
OPENSDK_ROOT="$(cd -- "$APP_SOURCE_DIR/../../../.." && pwd)"
export APP_SOURCE_DIR
export BUILD_DIR="${BUILD_DIR:-$OPENSDK_ROOT/gccout/demo_badge_lcd/${NCS_VERSION:-v3.4.0}/build}"
exec "$OPENSDK_ROOT/examples/nrf54LM20B/demo/dzbj/build.sh" "$@"
