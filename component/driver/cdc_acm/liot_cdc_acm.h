/* SPDX-License-Identifier: Apache-2.0 */
#ifndef LIOT_CDC_ACM_H
#define LIOT_CDC_ACM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

typedef struct
{
    bool initialized;
    bool connected;
    uint32_t queued_blocks;
    uint32_t accepted_blocks;
    uint32_t dropped_blocks;
    uint32_t submitted_blocks;
    uint32_t submitted_bytes;
    uint32_t transport_errors;
    uint32_t rx_received_bytes;
    uint32_t rx_dropped_bytes;
    int last_error;
} liot_cdc_acm_stats_t;

/* One CDC ACM instance, shared by logs and application data. No device-object
 * registration is needed for this fixed transport. USB is initialized once;
 * repeated successful init is idempotent. It never waits for host/DTR.
 * All public calls require thread context; valid ISR requests fail with
 * -EWOULDBLOCK. No heap allocations or blocking enqueue operations.
 */
int liot_cdc_acm_init(void);
bool liot_cdc_acm_ready(void);
/* Copy one complete block, including before init for bounded boot buffering.
 * 0 = owned copy queued; -EBUSY = queue lock busy; -ENOSPC = queue full;
 * -EMSGSIZE = size exceeds OPENSDK_CDC_ACM_TX_BLOCK_SIZE. No truncation.
 * Full queues reject newest data. A worker handles bounded FIFO submission.
 */
int liot_cdc_acm_write(const void *data, size_t size);
/* Nonblocking, single-consumer raw receive stream. Caller owns the buffer.
 * 0 = received > 0; -EAGAIN = empty; -ENOTCONN = no active terminal.
 * received is always reset to zero first. No command parsing or echo.
 * RX overflow/session closure may drop bytes, reported in stats; applications
 * must frame and acknowledge commands themselves. Wait for the device prompt
 * after opening DTR before sending data; pre-open RX bytes are discarded.
 */
int liot_cdc_acm_read(void *data, size_t capacity, size_t *received);
int liot_cdc_acm_get_stats(liot_cdc_acm_stats_t *stats);
/* Drain the first acquired queue snapshot within timeout_ms. 0 timeout checks
 * only (-EAGAIN if pending). FIFO submission is not host acknowledgement;
 * failed/partially submitted blocks are dropped/count as errors, never replayed.
 */
int liot_cdc_acm_flush(uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif
#endif
