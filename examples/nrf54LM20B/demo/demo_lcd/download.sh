#!/bin/bash
set -euo pipefail
APP_SOURCE_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
OPENSDK_ROOT="$(cd -- "$APP_SOURCE_DIR/../../../.." && pwd)"
export APP_SOURCE_DIR
export BUILD_DIR="${BUILD_DIR:-$OPENSDK_ROOT/gccout/demo_lcd/${NCS_VERSION:-v3.4.0}/build}"
for arg in "$@"; do
    if [[ "$arg" == --sqspi ]]; then
        echo "demo_lcd has one benchmark image; --sqspi is a demo_dzbj option." >&2
        exit 2
    fi
done
exec "$APP_SOURCE_DIR/../demo_dzbj/download.sh" "$@"
