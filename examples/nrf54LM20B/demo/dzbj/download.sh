#!/bin/bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage: download.sh [--sqspi] [--dry-run|--diagnose] [-- <west flash arguments>]

Flash the watch application; --sqspi forwards to the standalone sQSPI example.
--dry-run prints the command without connecting to or programming a device.
--diagnose checks the runner and lists devices without programming a device.
The script skips rebuilding. Run build.sh or make sqspi first.

Environment overrides (same dependency locations as build.sh):
  BUILD_DIR, NCS_VERSION, NCS_BASE, TOOLCHAIN_VERSION, TOOLCHAIN_BASE, VENV_DIR
  RUNNER: flash runner, default nrfutil (alternative: jlink)

Examples:
  ./download.sh
  ./download.sh --sqspi
  ./download.sh --dry-run
  ./download.sh --diagnose
  ./download.sh -- --dev-id 123456789
EOF
}

for arg in "$@"; do
    if [[ "$arg" == --sqspi ]]; then
        forwarded=()
        for item in "$@"; do
            [[ "$item" == --sqspi ]] || forwarded+=("$item")
        done
        exec "$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)/../sqspi/download.sh" "${forwarded[@]}"
    fi
done
image=build
dry_run=false
diagnose=false
flash_args=()
while (( $# )); do
    case "$1" in
        --sqspi) image=sqspi; shift ;;
        --dry-run) dry_run=true; shift ;;
        --diagnose) diagnose=true; shift ;;
        -h|--help) usage; exit 0 ;;
        --) shift; flash_args=("$@"); break ;;
        *) echo "Unknown option: $1 (use --help)" >&2; exit 2 ;;
    esac
done

PROJECT_DIR="${APP_SOURCE_DIR:-$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)}"
PROJECT_DIR="$(cd -- "$PROJECT_DIR" && pwd)"
OPENSDK_ROOT="$(cd -- "$PROJECT_DIR/../../../.." && pwd)"
NCS_VERSION="${NCS_VERSION:-v3.4.0}"
TOOLCHAIN_VERSION="${TOOLCHAIN_VERSION:-fbf7391cab}"
BUILD_DIR="${BUILD_DIR:-$OPENSDK_ROOT/gccout/demo_dzbj/$NCS_VERSION/$image}"
VENV_DIR="${VENV_DIR:-$OPENSDK_ROOT/../.venv}"
RUNNER="${RUNNER:-nrfutil}"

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

# Resolve a caller-supplied relative output path before entering the NCS workspace.
if [[ ! -d "$BUILD_DIR" ]]; then
    echo "Build directory not found: $BUILD_DIR. Compile the selected image first." >&2
    exit 1
fi
BUILD_DIR="$(cd -- "$BUILD_DIR" && pwd)"
for required in "$BUILD_DIR/CMakeCache.txt" "$BUILD_DIR/zephyr/runners.yaml" \
                "$BUILD_DIR/zephyr/zephyr.hex" "$VENV_DIR/bin/python" \
                "$NCS_BASE/nrf/west.yml" "$NCS_BASE/.west/config"; do
    if [[ ! -f "$required" ]]; then
        echo "Missing flash dependency: $required" >&2
        exit 1
    fi
done

# Always use this interpreter, even in an activated NCS toolchain terminal.
# Add SDK packages as a fallback, after the virtualenv's own packages. Putting
# the entire SDK site-packages first can load unrelated native extensions.
VENV_DIR="$(cd -- "$VENV_DIR" && pwd)"
NCS_BASE="$(cd -- "$NCS_BASE" && pwd)"
export ZEPHYR_BASE="$NCS_BASE/zephyr"
export PATH="$VENV_DIR/bin:$HOME/.local/bin:$TOOLCHAIN_BASE/opt/bin:$TOOLCHAIN_BASE/usr/local/bin:$TOOLCHAIN_BASE/usr/bin:$PATH"
sdk_packages="$TOOLCHAIN_BASE/usr/local/lib/python3.12/site-packages"
west_python=(env -u PYTHONPATH -u PYTHONHOME "$VENV_DIR/bin/python" -X faulthandler
    -c 'import sys; sys.path.append(sys.argv.pop(1)); from west.app.main import main; main()'
    "$sdk_packages")

cd "$NCS_BASE"
command=(flash --no-rebuild -d "$BUILD_DIR" --runner "$RUNNER" "${flash_args[@]}")
echo "Image: $BUILD_DIR/zephyr/zephyr.hex"
echo "Python: $VENV_DIR/bin/python"
printf 'Command: west '
printf '%q ' "${command[@]}"
printf '\n'
if "$dry_run"; then
    exit 0
fi
if "$diagnose"; then
    "${west_python[@]}" --version
    # Ignore user flash arguments in diagnostics so no programming is possible.
    "${west_python[@]}" flash --no-rebuild -d "$BUILD_DIR" --runner "$RUNNER" --context
    if [[ "$RUNNER" == nrfutil ]]; then
        command -v nrfutil
        nrfutil --version
        nrfutil --json device list
    fi
    exit 0
fi
exec "${west_python[@]}" "${command[@]}"
