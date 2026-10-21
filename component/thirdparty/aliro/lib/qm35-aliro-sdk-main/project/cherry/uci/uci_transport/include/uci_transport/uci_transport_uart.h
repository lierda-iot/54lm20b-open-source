/*
 * Header file for for uart uci transport.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <uci/uci.h>

struct uci_transport *uci_transport_uart_create(void);
void uci_transport_uart_destroy(struct uci_transport *transport);

struct uci_transport_uart {
	struct uci *uci;
	struct uci_transport base;
	struct uci_blk *uci_pkt;
	struct uci_blk *uci_pkt_ready;
#ifdef CONFIG_UCI_ZEPHYR
	struct k_work work_uart_packet_received;
	struct k_work_q uart_work_q;
	const struct device *uart;
	uint16_t uart_data_len;
	struct k_timer pending_packet_timer;
#endif
};
