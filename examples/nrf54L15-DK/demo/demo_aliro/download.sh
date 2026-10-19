#!/bin/bash
set -euo pipefail
PROJECT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
OPENSDK_ROOT="$(cd -- "$PROJECT_DIR/../../../.." && pwd)"
source "$OPENSDK_ROOT/tools/build/environment.sh"
export PATH="$VENV_DIR/bin:$HOME/.local/bin:$PATH"
dry_run=false
variant=build
flash_args=()
while (( $# )); do
    case "$1" in
        --dry-run) dry_run=true ;;
        --release) variant=release ;;
        --) shift; flash_args+=("$@"); break ;;
        *) flash_args+=("$1") ;;
    esac
    shift
done
BUILD_DIR="${BUILD_DIR:-$OPENSDK_ROOT/gccout/demo_aliro/$NCS_VERSION/$variant}"
RUNNER="${RUNNER:-nrfutil}"
if [[ ! -f "$BUILD_DIR/domains.yaml" ]]; then
    echo "Missing sysbuild domains: $BUILD_DIR/domains.yaml; run ./build.sh first." >&2
    exit 1
fi
BUILD_DIR="$(cd -- "$BUILD_DIR" && pwd)"
sdk_packages="$TOOLCHAIN_BASE/usr/local/lib/python3.12/site-packages"
west_python=(env -u PYTHONPATH -u PYTHONHOME "$VENV_DIR/bin/python" -X faulthandler
    -c 'import sys; sys.path.append(sys.argv.pop(1)); from west.app.main import main; main()'
    "$sdk_packages")
# Validate every domain selected for flashing, including factory data and bootloader.
env -u PYTHONPATH -u PYTHONHOME "$VENV_DIR/bin/python" - "$BUILD_DIR" "$sdk_packages" <<'PY'
import sys
from pathlib import Path
sys.path.append(sys.argv[2])
import yaml
root = Path(sys.argv[1])
data = yaml.safe_load((root / 'domains.yaml').read_text())
domains = {d['name']: Path(d['build_dir']) for d in data['domains']}
for name in data['flash_order']:
    folder = domains[name]
    if not folder.is_relative_to(root):
        raise SystemExit(f'Domain outside selected build: {folder}')
    runner_file = folder / 'zephyr/runners.yaml'
    if not runner_file.is_file():
        raise SystemExit(f'Missing runners: {runner_file}')
    config = yaml.safe_load(runner_file.read_text())['config']
    image = Path(config['hex_file'])
    if not image.is_absolute():
        image = runner_file.parent / image
    if not image.is_file():
        raise SystemExit(f'Missing image: {image}')
    print(f'Image [{name}]: {image}')
PY
command=(flash --no-rebuild -d "$BUILD_DIR" --runner "$RUNNER" "${flash_args[@]}")
printf 'Command: west '
printf '%q ' "${command[@]}"
printf '\n'
if "$dry_run"; then
    exit 0
fi
cd "$NCS_BASE"
exec "${west_python[@]}" "${command[@]}"
