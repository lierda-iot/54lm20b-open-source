/* SPDX-License-Identifier: Apache-2.0 */
#ifndef LIOT_CDC_ACM_PORT_H
#define LIOT_CDC_ACM_PORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Internal platform contract. USB/UART types remain in the implementation.
 * This port owns the sole USB initialization, callback and worker. It must
 * never produce logs through its own CDC transport. */
bool liot_cdc_acm_port_in_isr(void);
int liot_cdc_acm_port_lock(void);
void liot_cdc_acm_port_unlock(void);
uint64_t liot_cdc_acm_port_uptime_ms(void);
void liot_cdc_acm_port_sleep_ms(uint32_t milliseconds);
int liot_cdc_acm_port_worker_start(bool (*pump)(void));
void liot_cdc_acm_port_wake(void);
int liot_cdc_acm_port_init(void);
bool liot_cdc_acm_port_ready(void);
/* Single writer, finite total wait; no caller-buffer access after return.
 * accepted counts bytes copied into the native CDC FIFO, including on error.
 * FIFO fill happens only in the native CDC callback context. */
int liot_cdc_acm_port_write(const void *data, size_t size, size_t *accepted, uint32_t timeout_ms);
int liot_cdc_acm_port_read(void *data, size_t capacity, size_t *received);
void liot_cdc_acm_port_get_rx_stats(uint32_t *received, uint32_t *dropped);

#endif
