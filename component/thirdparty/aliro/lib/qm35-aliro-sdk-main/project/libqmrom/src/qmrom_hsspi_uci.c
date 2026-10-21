/*
 * SPDX-FileCopyrightText: Copyright (c) 2024 Qorvo, Inc.
 * SPDX-License-Identifier: GPL-2.0 OR Apache-2.0
 */

#include <errno.h>
#include <poll.h>
#include <stddef.h>

#include <qmutils/qmutils.h>

#include "qmrom_hsspi.h"
#include "qmrom_log.h"
#include "qmrom_utils.h"

#include "qmrom_hsspi_priv.h"

#ifdef USE_MOCK
void *qmrom_alloc_mock(size_t size);
#undef qmrom_alloc
#define qmrom_alloc(s) qmrom_alloc_mock(s)
void qmrom_free_mock(void *ptr);
#undef qmrom_free
#define qmrom_free(p) qmrom_free_mock(p)
int poll_mock(struct pollfd *fds, nfds_t nfds, int timeout);
#define poll(f, n, t) poll_mock(f, n, t)
int qmchannel_getfd_mock(qmhandle hnd);
#define qmchannel_getfd(h) qmchannel_getfd_mock(h)
int qmchannel_getpollevent_mock(qmhandle hnd);
#define qmchannel_getpollevent(h) qmchannel_getpollevent_mock(h)
int qmchannel_setbuf_mock(qmhandle hnd, void *buf, size_t len);
#define qmchannel_setbuf(h, b, l) qmchannel_setbuf_mock(h, b, l)
int qmchannel_read_mock(qmhandle hnd);
#define qmchannel_read(h) qmchannel_read_mock(h)
int qmchannel_write_mock(qmhandle hnd, void *buf, size_t len);
#define qmchannel_write(h, b, l) qmchannel_write_mock(h, b, l)
qmhandle qmu_hsspi_init_mock(qmchannel_callback cb, void *cb_data);
#define qmu_hsspi_init(c, d) qmu_hsspi_init_mock(c, d)
int qmu_hsspi_destroy_mock(qmhandle hnd);
#define qmu_hsspi_destroy(h) qmu_hsspi_destroy_mock(h)
int qmu_reset_mock(qmhandle hnd, bool bootrom);
#define qmu_reset(h, b) qmu_reset_mock(h, b)
int qmu_disable_irq_mock(qmhandle hnd);
#define qmu_disable_irq(h) qmu_disable_irq_mock(h)
int qmu_enable_irq_mock(qmhandle hnd);
#define qmu_enable_irq(h) qmu_enable_irq_mock(h)
int qmu_wait_for_irq_line_mock(qmhandle hnd, int timeout_ms);
#define qmu_wait_for_irq_line(h, t) qmu_wait_for_irq_line_mock(h, t)
int qmu_raw_transfer_mock(qmhandle hnd, void *tx_buf, void *rx_buf,
			  size_t rx_len);
#define qmu_raw_transfer(h, t, r, l) qmu_raw_transfer_mock(h, t, r, l)
#endif /* USE_MOCK */

struct qmrom_hsspi_uci_handle {
	struct qmrom_hsspi_handle base;
	qmhandle channel;
};

static int channel_callback(void *cb_data, void *buf, size_t len)
{
	return len;
}

struct qmrom_hsspi_handle *qmrom_hsspi_uci_init(void *init_data)
{
	struct qmrom_hsspi_uci_handle *hsspi;

	hsspi = qmrom_alloc(sizeof(struct qmrom_hsspi_uci_handle));
	if (!hsspi) {
		LOG_ERR("Memory allocation failed\n");
		return NULL;
	}
	hsspi->base.ops = &qmrom_hsspi_uci_ops;

	hsspi->channel = qmu_hsspi_init(channel_callback, hsspi);
	if (!hsspi->channel) {
		LOG_ERR("Failed to initialize channel\n");
		goto error;
	}

	return &hsspi->base;
error:
	qmrom_free(hsspi);
	return NULL;
}

static int qmrom_hsspi_uci_deinit(struct qmrom_hsspi_handle *handle)
{
	struct qmrom_hsspi_uci_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_uci_handle, base);

	qmu_hsspi_destroy(hsspi->channel);
	qmrom_free(hsspi);
	return 0;
}

static int qmrom_hsspi_uci_poll(struct qmrom_hsspi_handle *handle)
{
	struct qmrom_hsspi_uci_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_uci_handle, base);
	struct pollfd pfd;

	pfd.fd = qmchannel_getfd(hsspi->channel);
	pfd.events = qmchannel_getpollevent(hsspi->channel);

	return poll(&pfd, 1, qmrom_hsspi_get_poll_timeout(handle));
}

static int qmrom_hsspi_uci_read(struct qmrom_hsspi_handle *handle, void *buf,
				unsigned int size)
{
	struct qmrom_hsspi_uci_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_uci_handle, base);
	int ret;

	ret = qmchannel_setbuf(hsspi->channel, buf, size);
	if (ret < 0) {
		LOG_ERR("Failed to set channel buffer: %d\n", ret);
		return ret;
	}

	ret = qmchannel_read(hsspi->channel);
	if (ret < 0) {
		LOG_ERR("Failed to read from channel: %d\n", ret);
		return ret;
	}

	LOG_DBG("\nRead %d bytes:\n", ret);
	hexdump(LOG_DBG, buf, ret);

	return ret;
}

static int qmrom_hsspi_uci_write(struct qmrom_hsspi_handle *handle,
				 const void *buf, unsigned int size)
{
	struct qmrom_hsspi_uci_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_uci_handle, base);
	int ret;

	ret = qmchannel_write(hsspi->channel, (void *)buf, size);
	if (ret < 0) {
		LOG_ERR("Failed to write to channel: %d\n", ret);
		return ret;
	}

	LOG_DBG("\nWrote %d bytes:\n", size);
	hexdump(LOG_DBG, buf, size);

	return ret;
}

static int qmrom_hsspi_uci_reset(struct qmrom_hsspi_handle *handle,
				 bool bootrom)
{
	struct qmrom_hsspi_uci_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_uci_handle, base);

	return qmu_reset(hsspi->channel, bootrom);
}

static int qmrom_hsspi_uci_disable_irq(struct qmrom_hsspi_handle *handle)
{
	struct qmrom_hsspi_uci_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_uci_handle, base);

	return qmu_disable_irq(hsspi->channel);
}

static int qmrom_hsspi_uci_enable_irq(struct qmrom_hsspi_handle *handle)
{
	struct qmrom_hsspi_uci_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_uci_handle, base);

	return qmu_enable_irq(hsspi->channel);
}

static int qmrom_hsspi_uci_wait_for_irq_line(struct qmrom_hsspi_handle *handle)
{
	struct qmrom_hsspi_uci_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_uci_handle, base);

	return qmu_wait_for_irq_line(hsspi->channel,
				     qmrom_hsspi_get_poll_timeout(handle));
}

static int qmrom_hsspi_uci_raw_transfer(struct qmrom_hsspi_handle *handle,
					void *tx_buf, void *rx_buf,
					unsigned int size)
{
	struct qmrom_hsspi_uci_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_uci_handle, base);
	int ret;

	ret = qmu_raw_transfer(hsspi->channel, tx_buf, rx_buf, size);
	if (ret < 0) {
		LOG_ERR("Failed to perform raw transfer: %d\n", ret);
		return ret;
	}

	LOG_DBG("\nTransferred %d bytes:\n", size);
	hexdump(LOG_DBG, tx_buf, size);
	hexdump(LOG_DBG, rx_buf, size);

	return ret;
}

const struct qmrom_hsspi_ops qmrom_hsspi_uci_ops = {
	.init = qmrom_hsspi_uci_init,
	.deinit = qmrom_hsspi_uci_deinit,
	.poll = qmrom_hsspi_uci_poll,
	.read = qmrom_hsspi_uci_read,
	.write = qmrom_hsspi_uci_write,
	.reset = qmrom_hsspi_uci_reset,
	.disable_irq = qmrom_hsspi_uci_disable_irq,
	.enable_irq = qmrom_hsspi_uci_enable_irq,
	.wait_for_irq_line = qmrom_hsspi_uci_wait_for_irq_line,
	.raw_transfer = qmrom_hsspi_uci_raw_transfer,
};
