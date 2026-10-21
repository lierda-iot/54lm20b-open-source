/*
 * Implementation for uart uci transport.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#define _GNU_SOURCE 1

#include <uci_transport/uci_transport_uart.h>
extern unsigned int uci_log_level;
#define LOG_TAG "qorvo.uwb.uci_transport"
#define QLOG_CURRENT_LEVEL uci_log_level
#include <qlog.h>
#include <qmalloc.h>
#include <qtils.h>
#include <stdint.h>
#include <uci/uci.h>

static void uci_transport_uart_attach(struct uci_transport *tr,
				      struct uci *uci);
static void uci_transport_uart_detach(struct uci_transport *tr);
static void uci_transport_uart_packet_send_ready(struct uci_transport *tr);
static void uci_transport_uart_send_raw(struct uci_transport *tr,
					struct uci_blk *p);

static struct uci_transport_ops g_uci_transport_uart_ops = {
	.attach = uci_transport_uart_attach,
	.detach = uci_transport_uart_detach,
	.packet_send_ready = uci_transport_uart_packet_send_ready,
	.packet_send_raw = uci_transport_uart_send_raw,
};

static struct uci_transport g_uci_transport_uart = {
	.ops = &g_uci_transport_uart_ops,
};

/* Zephyr specific. */
#ifdef CONFIG_UCI_ZEPHYR
#include <shell_utils.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>

#define TRANSPORT_UART_STACK_SIZE 1024
#define TRANSPORT_UART_PRIORITY 1

/* 0x3 = message type notification (3 bits) / OxF = (GID 4 bits) */
#define MT_GID_OID_EXIT_HIGH (0x03 << 5 | 0xF)
/* 0x3F = OID (6bits) */
#define MT_GID_OID_EXIT_LOW 0x3F
/* Time out for an UCI packet at 115200 bps 8N1:
 * UCI_MAX_PACKET_SIZE * 10 bits * (1/115200) = 22.5 ms, take 50 ms */
#define PENDING_PACKET_TIMEOUT_MS 50

K_THREAD_STACK_DEFINE(transport_uart_stack, TRANSPORT_UART_STACK_SIZE);

static const struct k_work_queue_config uart_work_q_config = {
	.name = "uartworkq",
	.no_yield = false,
	.essential = false,
};

static void pending_packet_timer(struct k_timer *timer_id)
{
	struct uci_transport_uart *transport_uart = qparent_of(
		timer_id, struct uci_transport_uart, pending_packet_timer);
	/* Time out on the received UCI packet, reset the receiver state. */

	transport_uart->uart_data_len = 0;
}

static bool uci_transport_uart_handle_rx(struct uci_transport_uart *tr,
					 const struct device *dev)
{
	struct uci_blk *pkt = tr->uci_pkt;
	uint8_t buf, *bufp;
	int ret;

	bufp = pkt ? (pkt->data + tr->uart_data_len) : &buf;
	ret = uart_fifo_read(dev, bufp, 1);
	/* Error or no data or missing pkt. */
	if (ret <= 0 || !pkt)
		return false;
	if (tr->uart_data_len == 0) {
		/* Start the timer at the first byte of the UCI header. */
		k_timer_start(&tr->pending_packet_timer,
			      K_MSEC(PENDING_PACKET_TIMEOUT_MS), K_NO_WAIT);
	}
	tr->uart_data_len += ret;

	if (tr->uart_data_len == UCI_PACKET_HEADER_SIZE) {
		if (*(uint32_t *)pkt->data == 0xFFFFFFFF) {
			/* The magic 0xFFFFFFFF is received, set specific packet
			 * to indicate a exit request. */
			pkt->data[0] = MT_GID_OID_EXIT_HIGH;
			pkt->data[1] = MT_GID_OID_EXIT_LOW;
			pkt->data[2] = 0x00;
			pkt->data[3] = 0x00;
			pkt->len = 4;
		} else {
			/* The uci packet header is fully received. */
			pkt->len = UCI_PACKET_HEADER_SIZE +
				   uci_packet_hdr_get_payload_size(pkt->data);
		}
	}

	if (tr->uart_data_len == pkt->len) {
		/* The entire uci packet is received, send it via the work queue. */
		tr->uci_pkt = NULL;
		tr->uci_pkt_ready = pkt;
		k_timer_stop(&tr->pending_packet_timer);
		tr->uart_data_len = 0;
		k_work_submit_to_queue(&tr->uart_work_q,
				       &tr->work_uart_packet_received);

		/* Allocate a new uci packet for the next packet . */
		tr->uci_pkt =
			uci_packet_recv_alloc(tr->uci, UCI_MAX_PACKET_SIZE);
		if (tr->uci_pkt == NULL) {
			QLOGE("uci_packet_recv_alloc error in %s", __func__);
			return false;
		}
	}
	return true;
}

void uci_transport_uart_callback(const struct device *dev, void *user_data)
{
	struct uci_transport_uart *transport_uart =
		(struct uci_transport_uart *)user_data;

	uart_irq_update(dev);
	if (uart_irq_rx_ready(dev)) {
		/* On some platform (nrf52840), in uart interrupt driven, only
		 * one byte is read each time. */
		while (uci_transport_uart_handle_rx(transport_uart, dev))
			;
	}
}

static void uci_transport_uart_packet_received_zephyr(struct k_work *work)
{
	struct uci_transport_uart *transport_uart = qparent_of(
		work, struct uci_transport_uart, work_uart_packet_received);

	/* Handle this UCI message. */
	uci_packet_recv(transport_uart->uci, transport_uart->uci_pkt_ready);
}

static int uci_transport_uart_write_zephyr(struct uci_transport *tr, void *buf,
					   size_t len)
{
	struct uci_transport_uart *transport_uart =
		qparent_of(tr, struct uci_transport_uart, base);
	for (int i = 0; i < len; i++) {
		uart_poll_out(transport_uart->uart, ((unsigned char *)buf)[i]);
	}
	return 0;
}

#endif /* CONFIG_UCI_ZEPHYR */

static int uci_transport_uart_write(struct uci_transport *tr, void *buf,
				    size_t len)
{
#ifdef CONFIG_UCI_ZEPHYR
	return uci_transport_uart_write_zephyr(tr, buf, len);
#endif /* CONFIG_UCI_ZEPHYR */
	/* Function not implemented on other OS than Zephyr. */
	return -ENOSYS; /* Or ENOTSUP ? */
}

struct uci_transport *uci_transport_uart_create(void)
{
	struct uci_transport_uart *transport_uart = NULL;
	int ret;

	/* Allocate resources */
	transport_uart = qcalloc(1, sizeof(*transport_uart));
	if (!transport_uart) {
		return NULL;
	}
	transport_uart->base = g_uci_transport_uart;
#ifdef CONFIG_UCI_ZEPHYR
	k_work_queue_init(&transport_uart->uart_work_q);
	k_work_queue_start(&transport_uart->uart_work_q, transport_uart_stack,
			   K_THREAD_STACK_SIZEOF(transport_uart_stack),
			   TRANSPORT_UART_PRIORITY, &uart_work_q_config);
	k_work_init(&transport_uart->work_uart_packet_received,
		    uci_transport_uart_packet_received_zephyr);
	transport_uart->uart = DEVICE_DT_GET(DT_CHOSEN(zephyr_shell_uart));
	if (!device_is_ready(transport_uart->uart)) {
		QLOGE("Uart device %s is not ready",
		      transport_uart->uart->name);
		qfree(transport_uart);
		return NULL;
	}
	ret = shell_uart_configure(115200, false);
	if (ret) {
		QLOGE("Could not configure uart device %s: %d",
		      transport_uart->uart->name, ret);
		qfree(transport_uart);
		return NULL;
	}
	k_timer_init(&transport_uart->pending_packet_timer,
		     pending_packet_timer, NULL);
#endif /* CONFIG_UCI_ZEPHYR */
	return &transport_uart->base;
}

void uci_transport_uart_destroy(struct uci_transport *tr)
{
	struct uci_transport_uart *transport_uart =
		qparent_of(tr, struct uci_transport_uart, base);

	if (transport_uart->uci_pkt) {
		QLOGW("Transport destroyed without being detached!");
		uci_packet_recv_free_all(transport_uart->uci,
					 transport_uart->uci_pkt);
		transport_uart->uci_pkt = NULL;
	}

	qfree(transport_uart);
}

static void uci_transport_uart_attach(struct uci_transport *tr, struct uci *uci)
{
	struct uci_transport_uart *transport_uart =
		qparent_of(tr, struct uci_transport_uart, base);
	int ret;

	transport_uart->uci = uci;
	/* Pre-allocate an UCI packet. */
	transport_uart->uci_pkt =
		uci_packet_recv_alloc(transport_uart->uci, UCI_MAX_PACKET_SIZE);
	if (transport_uart->uci_pkt == NULL) {
		QLOGE("uci_packet_recv_alloc error in %s", __func__);
		return;
	}
	transport_uart->uart_data_len = 0;

	/* Connect uart to user_uart_callback. */
	ret = uart_irq_callback_user_data_set(transport_uart->uart,
					      uci_transport_uart_callback,
					      transport_uart);
	if (ret != 0) {
		QLOGE("Failed to configure the irq user callback %d", ret);
	}
	/* Disable uart tx irq: uart tx use the blocking poll api uart_poll_out(). */
	uart_irq_tx_disable(transport_uart->uart);
	uart_irq_rx_enable(transport_uart->uart);
}

static void uci_transport_uart_detach(struct uci_transport *tr)
{
	struct uci_transport_uart *transport_uart =
		qparent_of(tr, struct uci_transport_uart, base);
	if (!transport_uart->uci) {
		QLOGW("Transport detached without being attached!");
		return;
	}

	/* Disable the uart interrupts. */
	uart_irq_rx_disable(transport_uart->uart);

	if (transport_uart->uci_pkt) {
		uci_packet_recv_free_all(transport_uart->uci,
					 transport_uart->uci_pkt);
		transport_uart->uci_pkt = NULL;
	}
	transport_uart->uci = NULL;
}

static void uci_transport_uart_packet_send_ready(struct uci_transport *tr)
{
	struct uci_transport_uart *transport_uart =
		qparent_of(tr, struct uci_transport_uart, base);
	struct uci_blk *p;
	int r = 0;

	while ((p = uci_packet_send_get_ready(transport_uart->uci))) {
		r = uci_transport_uart_write(tr, p->data, p->len);
		uci_packet_send_done(transport_uart->uci, p, r < 0 ? r : 0);
	}
}

static void uci_transport_uart_send_raw(struct uci_transport *tr,
					struct uci_blk *p)
{
	uci_transport_uart_write(tr, p->data, p->len);
}
