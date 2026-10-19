/*
 * Copyright (c) 2025 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "uh_port.h"
#include "uh_intf_cfg.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <string.h>

LOG_MODULE_REGISTER(uh_port, CONFIG_UWB_MK8000_LOG_LEVEL);

/* External UART interface functions */
extern void uh_uart_open(uint32_t bus_id);
extern int32_t uh_uart_send(uint32_t bus_id, uint32_t uwbs_id, uint8_t const *buf, uint16_t len);
extern void uh_uart_recov_from_timeout(uint32_t bus_id, uint32_t uwbs_id);

void uh_intf_open(uint32_t bus_id)
{
	LOG_INF("uh_intf_open: bus_id=%u", bus_id);
	uh_uart_open(bus_id);
}

int32_t uh_send(uint32_t bus_id, uint32_t uwbs_id, uint8_t const *buf, uint16_t len)
{
	return uh_uart_send(bus_id, uwbs_id, buf, len);
}

void uh_buf_release(uint32_t bus_id, uint32_t uwbs_id, uint8_t const *ptr)
{
	/* Buffer is managed by UART driver, no action needed */
	(void)bus_id;
	(void)uwbs_id;
	(void)ptr;
}

void *uh_malloc(uint16_t len)
{
	return k_malloc(len);
}

void uh_free(void *ptr)
{
	k_free(ptr);
}

uint32_t uh_enter_critical(void)
{
	return irq_lock();
}

void uh_exit_critical(uint32_t key)
{
	irq_unlock(key);
}

void uh_recov_from_timeout(uint32_t bus_id, uint32_t uwbs_id)
{
	LOG_WRN("Timeout recovery: bus=%u uwbs=%u", bus_id, uwbs_id);
	uh_uart_recov_from_timeout(bus_id, uwbs_id);
}

uint32_t uh_get_tick(void)
{
	return k_uptime_get_32();
}
