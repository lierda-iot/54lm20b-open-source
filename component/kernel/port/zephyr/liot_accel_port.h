#pragma once
#include <stddef.h>
#include <stdint.h>

int liot_accel_port_read(uint8_t reg, uint8_t *data, size_t count);
int liot_accel_port_write(uint8_t reg, uint8_t value);
