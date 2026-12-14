#!/bin/bash
set -euo pipefail
TEST_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
TEST_OUT="$(mktemp -d /tmp/audio-recorder-stream-test.XXXXXX)"
trap 'rm -rf -- "$TEST_OUT"' EXIT
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -g -O1 \
    -fsanitize=address,undefined -fno-omit-frame-pointer \
    -I "$TEST_DIR/../src" "$TEST_DIR/streaming_test.c" \
    "$TEST_DIR/../src/audio_recorder_store.c" "$TEST_DIR/../src/audio_recorder_session.c" \
    -o "$TEST_OUT/streaming_test"
"$TEST_OUT/streaming_test"
