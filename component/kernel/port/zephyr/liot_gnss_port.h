#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

int liot_gnss_port_open(uint32_t baud);
/* Optional exclusive ISR sink for early capture. Released by port_close. */
typedef void (*liot_gnss_rx_sink)(const uint8_t *data, size_t size);
int liot_gnss_port_capture(uint32_t baud, liot_gnss_rx_sink sink);
void liot_gnss_port_close(void);
size_t liot_gnss_port_read(uint8_t *data, size_t size);
int liot_gnss_port_write(const uint8_t *data, size_t size);
bool liot_gnss_port_tx_enabled(void);
uint32_t liot_gnss_port_overruns(void);
