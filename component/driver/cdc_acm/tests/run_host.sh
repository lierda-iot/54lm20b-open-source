#!/bin/bash
set -euo pipefail
TEST_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
COMPONENT="$(cd -- "$TEST_DIR/../../.." && pwd)"
work="$(mktemp -d /tmp/opensdk-cdc-acm-test.XXXXXX)"
trap 'rm -rf "$work"' EXIT
for mode in cdc log; do
    extra=()
    if [[ "$mode" == log ]]; then
        extra=(-DTEST_LOG "$COMPONENT/kernel/lierda_api/liot_log/liot_log.c")
    fi
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -g \
        -DCONFIG_OPENSDK_LOG_RECORD_SIZE=128 \
        -DCONFIG_OPENSDK_CDC_ACM_TX_BLOCK_SIZE=256 \
        -DCONFIG_OPENSDK_CDC_ACM_TX_QUEUE_DEPTH=4 \
        -DCONFIG_OPENSDK_CDC_ACM_TX_TIMEOUT_MS=50 \
        -I"$TEST_DIR/.." -I"$COMPONENT/kernel/lierda_api/liot_log" \
        -I"$COMPONENT/kernel/port/zephyr" \
        "$TEST_DIR/../liot_cdc_acm.c" "${extra[@]}" \
        "$TEST_DIR/liot_cdc_acm_test.c" -o "$work/${mode}_test"
    "$work/${mode}_test"
done
