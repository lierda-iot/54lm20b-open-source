#!/bin/bash
set -euo pipefail
APP_SOURCE_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
OPENSDK_ROOT="$(cd -- "$APP_SOURCE_DIR/../../../.." && pwd)"
export APP_SOURCE_DIR
export BUILD_DIR="${BUILD_DIR:-$OPENSDK_ROOT/gccout/demo_codec/${NCS_VERSION:-v3.4.0}/build}"
for arg in "$@"; do
    if [[ "$arg" == --sqspi ]]; then
        echo "The codec example has a single playback image; --sqspi is unsupported." >&2
        exit 2
    fi
done
exec "$APP_SOURCE_DIR/../dzbj/download.sh" "$@"
