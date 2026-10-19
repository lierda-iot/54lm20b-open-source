/*
 * Copyright (c) 2025 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "uh_port.h"
#include "uh_intf_cfg.h"
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/logging/log.h>
#include <string.h>

LOG_MODULE_REGISTER(uh_uart, CONFIG_UWB_MK8000_LOG_LEVEL);

#define UART_RX_BUF_SIZE UH_RECV_BUF_LEN
#define UART_RX_BUF_COUNT UH_RECV_BUF_ITEMS

struct uart_context {
	const struct device *dev;
	uint32_t uwbs_id;
	uint8_t rx_bufs[UART_RX_BUF_COUNT][UART_RX_BUF_SIZE];
	uint8_t rx_idx;
	bool receiving_header;
	uint16_t expected_payload_len;
	struct k_sem tx_done;
};

static struct uart_context uart_ctx = {
	.uwbs_id = 0,
	.rx_idx = 0,
	.receiving_header = true,
};

extern void uh_sched_me(void);

static void uart_rx_handler(const struct device *dev, struct uart_event *evt, void *user_data)
{
	struct uart_context *ctx = user_data;
	uint8_t *buf = ctx->rx_bufs[ctx->rx_idx];

	switch (evt->type) {
	case UART_RX_RDY:
		if (evt->data.rx.len == 0) {
			break;
		}

		if (ctx->receiving_header &&
		    evt->data.rx.offset + evt->data.rx.len >= 4) {
			/* Got header, check payload length */
			uint16_t pld_len = evt->data.rx.buf[3];

			if (pld_len > (UART_RX_BUF_SIZE - 4)) {
				LOG_WRN("Payload too large: %u, dropping", pld_len);
				ctx->receiving_header = true;
				break;
			}

			ctx->expected_payload_len = pld_len;

			if (pld_len == 0 ||
			    evt->data.rx.offset + evt->data.rx.len >= 4 + pld_len) {
				/* Complete packet is already in this RX buffer */
				uint32_t bus_id = 0;
				uint16_t total_len = 4 + pld_len;
				LOG_INF("UART RX submit: idx=%u off=%u len=%u total=%u",
					ctx->rx_idx, evt->data.rx.offset, evt->data.rx.len,
					total_len);
				LOG_HEXDUMP_INF(buf, total_len, "UART RX packet");
				int32_t ret = uh_plat_submit_pkt(bus_id, ctx->uwbs_id,
								buf, total_len);
				if (ret != 0) {
					uh_buf_release(bus_id, ctx->uwbs_id, buf);
				} else {
					uh_sched_me();
				}

				/* Switch to next buffer */
				ctx->rx_idx = (ctx->rx_idx + 1) % UART_RX_BUF_COUNT;
				ctx->receiving_header = true;
			} else {
				/* Wait for payload */
				ctx->receiving_header = false;
			}
		} else if (!ctx->receiving_header) {
			/* Got payload, submit complete packet */
			uint32_t bus_id = 0;
			uint16_t total_len = 4 + ctx->expected_payload_len;

			int32_t ret = uh_plat_submit_pkt(bus_id, ctx->uwbs_id, buf, total_len);
			if (ret != 0) {
				uh_buf_release(bus_id, ctx->uwbs_id, buf);
			} else {
				uh_sched_me();
			}

			/* Switch to next buffer */
			ctx->rx_idx = (ctx->rx_idx + 1) % UART_RX_BUF_COUNT;
			ctx->receiving_header = true;
		}
		break;

	case UART_TX_DONE:
		k_sem_give(&ctx->tx_done);
		uh_plat_send_cmplt(0, ctx->uwbs_id);
		break;

	case UART_RX_BUF_REQUEST:
		/* Provide next buffer */
		uart_rx_buf_rsp(dev, ctx->rx_bufs[(ctx->rx_idx + 1) % UART_RX_BUF_COUNT],
				UART_RX_BUF_SIZE);
		break;

	case UART_RX_DISABLED:
		LOG_WRN("UART RX disabled");
		break;

	default:
		break;
	}
}

void uh_uart_open(uint32_t bus_id)
{
	if (bus_id != 0) {
		return;
	}

	uart_ctx.dev = DEVICE_DT_GET(DT_CHOSEN(uci_interface));
	if (!device_is_ready(uart_ctx.dev)) {
		LOG_ERR("UART device not ready");
		return;
	}

	k_sem_init(&uart_ctx.tx_done, 0, 1);

	int ret = uart_callback_set(uart_ctx.dev, uart_rx_handler, &uart_ctx);
	if (ret != 0) {
		LOG_ERR("Failed to set UART callback: %d", ret);
		return;
	}

	ret = uart_rx_enable(uart_ctx.dev, uart_ctx.rx_bufs[0], UART_RX_BUF_SIZE, 100);
	if (ret != 0) {
		LOG_ERR("Failed to enable UART RX: %d", ret);
		return;
	}

	LOG_INF("UART opened: bus_id=%u uwbs_id=%u", bus_id, uart_ctx.uwbs_id);
}

int32_t uh_uart_send(uint32_t bus_id, uint32_t uwbs_id, uint8_t const *buf, uint16_t len)
{
	if (bus_id != 0 || !uart_ctx.dev) {
		return -1;
	}

	int ret = uart_tx(uart_ctx.dev, buf, len, SYS_FOREVER_US);
	if (ret != 0) {
		LOG_ERR("UART TX failed: %d", ret);
		return -1;
	}

	/* Wait for TX complete */
	k_sem_take(&uart_ctx.tx_done, K_FOREVER);
	return 0;
}

void uh_uart_recov_from_timeout(uint32_t bus_id, uint32_t uwbs_id)
{
	LOG_WRN("UART timeout recovery");
	/* Reset RX state */
	uart_ctx.receiving_header = true;
}
