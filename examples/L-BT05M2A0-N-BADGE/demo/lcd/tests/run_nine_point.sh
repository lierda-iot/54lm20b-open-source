#!/bin/bash
set -euo pipefail
TEST_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d /tmp/badge-nine-test.XXXXXX)"
trap 'rm -rf "$work"' EXIT
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -g \
    -I"$TEST_DIR/../src" "$TEST_DIR/../src/nine_point.c" \
    "$TEST_DIR/nine_point_test.c" -o "$work/test"
"$work/test"
