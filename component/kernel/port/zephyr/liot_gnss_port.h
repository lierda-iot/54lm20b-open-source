#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

int liot_gnss_port_open(uint32_t baud);
void liot_gnss_port_close(void);
size_t liot_gnss_port_read(uint8_t *data, size_t size);
int liot_gnss_port_write(const uint8_t *data, size_t size);
bool liot_gnss_port_tx_enabled(void);
uint32_t liot_gnss_port_overruns(void);
