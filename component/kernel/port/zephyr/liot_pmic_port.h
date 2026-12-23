#ifndef LIOT_PMIC_PORT_H
#define LIOT_PMIC_PORT_H

#include <stdint.h>
#include <stddef.h>

/* Synchronous single-register access from thread context. */
int liot_pmic_port_read(uint8_t base, uint8_t offset, uint8_t *value);
int liot_pmic_port_read_burst(uint8_t base, uint8_t offset, uint8_t *values, size_t len);
int liot_pmic_port_write(uint8_t base, uint8_t offset, uint8_t value);

#endif
