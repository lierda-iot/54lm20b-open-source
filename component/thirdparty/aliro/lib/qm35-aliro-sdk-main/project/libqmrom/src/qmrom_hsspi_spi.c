/*
 * SPDX-FileCopyrightText: Copyright (c) 2021 Qorvo, Inc.
 * SPDX-License-Identifier: GPL-2.0 OR Apache-2.0
 */

#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "qmrom_endian.h"
#include "qmrom_hsspi.h"
#include "qmrom_log.h"
#include "qmrom_spi.h"
#include "qmrom_utils.h"

#include "qmrom_hsspi_priv.h"
#include "qmrom_hsspi_stc_header.h"

#define HSSPI_BUF_SIZE 4096
#define HSSPI_DELAY_US 100
#define RESET_BACKOFF_DURATION_MS 120

#ifdef USE_MOCK
void *qmrom_alloc_mock(size_t size);
#undef qmrom_alloc
#define qmrom_alloc(s) qmrom_alloc_mock(s)
void qmrom_free_mock(void *ptr);
#undef qmrom_free
#define qmrom_free(p) qmrom_free_mock(p)
int qmrom_spi_transfer_mock(struct qmrom_spi_handle *handle, const void *tx_buf,
			    void *rx_buf, unsigned int size);
#define qmrom_spi_transfer(h, t, r, s) qmrom_spi_transfer_mock(h, t, r, s)
int qmrom_spi_set_cs_level_mock(struct qmrom_spi_handle *handle, bool level);
#define qmrom_spi_set_cs_level(h, l) qmrom_spi_set_cs_level_mock(h, l)
int qmrom_spi_reset_device_mock(struct qmrom_spi_handle *handle);
#define qmrom_spi_reset_device(h) qmrom_spi_reset_device_mock(h)
int qmrom_spi_wait_for_irq_line_mock(struct qmrom_spi_handle *handle,
				     int timeout_ms);
#define qmrom_spi_wait_for_irq_line(h, t) qmrom_spi_wait_for_irq_line_mock(h, t)
#endif /* USE_MOCK */

struct qmrom_hsspi_spi_handle {
	struct qmrom_hsspi_handle base;
	struct qmrom_spi_handle *spi_handle;
	char *tx_buf;
	char *rx_buf;
};

struct qmrom_hsspi_handle *qmrom_hsspi_spi_init(void *init_data)
{
	struct qmrom_spi_handle *spi_handle = init_data;
	struct qmrom_hsspi_spi_handle *hsspi;

	if (!spi_handle)
		return NULL;

	hsspi = qmrom_alloc(sizeof(struct qmrom_hsspi_spi_handle));
	if (!hsspi) {
		LOG_ERR("Memory allocation failed\n");
		return NULL;
	}
	hsspi->base.ops = &qmrom_hsspi_spi_ops;
	hsspi->spi_handle = spi_handle;

	hsspi->tx_buf = qmrom_alloc(HSSPI_BUF_SIZE);
	if (!hsspi->tx_buf) {
		LOG_ERR("Memory allocation failed\n");
		goto error;
	}
	hsspi->rx_buf = qmrom_alloc(HSSPI_BUF_SIZE);
	if (!hsspi->rx_buf) {
		LOG_ERR("Memory allocation failed\n");
		goto error;
	}

	return &hsspi->base;
error:
	if (hsspi->tx_buf)
		qmrom_free(hsspi->tx_buf);
	qmrom_free(hsspi);
	return NULL;
}

static int qmrom_hsspi_spi_deinit(struct qmrom_hsspi_handle *handle)
{
	struct qmrom_hsspi_spi_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_spi_handle, base);

	qmrom_free(hsspi->tx_buf);
	qmrom_free(hsspi->rx_buf);
	qmrom_free(hsspi);
	return 0;
}

static int qmrom_hsspi_spi_poll(struct qmrom_hsspi_handle *handle)
{
	struct qmrom_hsspi_spi_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_spi_handle, base);
	int ret;

	ret = qmrom_spi_wait_for_irq_line(hsspi->spi_handle,
					  qmrom_hsspi_get_poll_timeout(handle));

	/* Add delay after IRQ line gets high to ensure SoC is really ready. */
	qmrom_usleep(HSSPI_DELAY_US);

	if (!ret)
		return 1;
	if (ret == SPI_ERR_IRQ_LINE_TIMEOUT)
		return 0;

	return ret;
}

static int qmrom_hsspi_spi_read(struct qmrom_hsspi_handle *handle, void *buf,
				unsigned int size)
{
	struct qmrom_hsspi_spi_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_spi_handle, base);
	struct stc *tx = (struct stc *)hsspi->tx_buf;
	struct stc *rx = (struct stc *)hsspi->rx_buf;
	int retries = HSSPI_RETRY_COUNT;
	int read_size;
	int ret;

	while (retries--) {
		/* First, do a pre-read. */
		tx->raw_header = 0;
		tx->header.host_flags.pre_read = 1;
		ret = qmrom_spi_transfer(hsspi->spi_handle, hsspi->tx_buf,
					 hsspi->rx_buf,
					 sizeof(struct stc_header));
		qmrom_usleep(HSSPI_DELAY_US);

		if (ret || !rx->header.soc_flags.out_waiting)
			goto loop_error;

		read_size = le16toh(rx->header.len);

		/* Then do a read. */
		tx->raw_header = 0;
		tx->header.host_flags.read = 1;
		tx->header.len = htole16(read_size);
		ret = qmrom_spi_transfer(hsspi->spi_handle, hsspi->tx_buf,
					 hsspi->rx_buf,
					 sizeof(struct stc_header) + read_size);
		qmrom_usleep(HSSPI_DELAY_US);

		if (ret || !rx->header.soc_flags.out_active)
			goto loop_error;

		memcpy(buf, rx->payload, read_size);

		return read_size;
	loop_error:
		if (retries) {
			LOG_ERR("Error reading from HSSPI, retrying\n");
			qmrom_msleep(HSSPI_RETRY_DELAY_MS);
		}
	}

	LOG_ERR("Error reading from HSSPI\n");

	return -EIO;
}

static int qmrom_hsspi_spi_write(struct qmrom_hsspi_handle *handle,
				 const void *buf, unsigned int size)
{
	struct qmrom_hsspi_spi_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_spi_handle, base);
	struct stc *tx = (struct stc *)hsspi->tx_buf;
	struct stc *rx = (struct stc *)hsspi->rx_buf;
	int retries = HSSPI_RETRY_COUNT;
	int ret;

	while (retries--) {
		/* Do a write. */
		tx->raw_header = 0;
		tx->header.host_flags.write = 1;
		tx->header.len = htole16(size);
		memcpy(tx->payload, buf, size);
		ret = qmrom_spi_transfer(hsspi->spi_handle, hsspi->tx_buf,
					 hsspi->rx_buf,
					 sizeof(struct stc_header) + size);
		qmrom_usleep(HSSPI_DELAY_US);

		if (ret || !rx->header.soc_flags.ready)
			goto loop_error;

		return size;
	loop_error:
		if (retries) {
			LOG_ERR("Error writing to HSSPI, retrying\n");
			qmrom_msleep(HSSPI_RETRY_DELAY_MS);
		}
	}

	LOG_ERR("Error writing to HSSPI\n");

	return -EIO;
}

static int qmrom_hsspi_spi_reset(struct qmrom_hsspi_handle *handle,
				 bool bootrom)
{
	struct qmrom_hsspi_spi_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_spi_handle, base);

	if (bootrom)
		qmrom_spi_set_cs_level(hsspi->spi_handle, false);

	qmrom_spi_reset_device(hsspi->spi_handle);

	qmrom_msleep(RESET_BACKOFF_DURATION_MS);

	if (bootrom)
		qmrom_spi_set_cs_level(hsspi->spi_handle, true);

	return 0;
}

int qmrom_hsspi_spi_wait_for_irq_line(struct qmrom_hsspi_handle *handle)
{
	struct qmrom_hsspi_spi_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_spi_handle, base);
	int ret;

	ret = qmrom_spi_wait_for_irq_line(hsspi->spi_handle,
					  qmrom_hsspi_get_poll_timeout(handle));

	/* Add delay after IRQ line gets high to ensure SoC is really ready. */
	qmrom_usleep(HSSPI_DELAY_US);

	return ret;
}

int qmrom_hsspi_spi_raw_transfer(struct qmrom_hsspi_handle *handle,
				 void *tx_buf, void *rx_buf, unsigned int size)
{
	struct qmrom_hsspi_spi_handle *hsspi =
		container_of(handle, struct qmrom_hsspi_spi_handle, base);
	int ret;

	ret = qmrom_spi_transfer(hsspi->spi_handle, tx_buf, rx_buf, size);
	qmrom_usleep(HSSPI_DELAY_US);

	return ret;
}

const struct qmrom_hsspi_ops qmrom_hsspi_spi_ops = {
	.init = qmrom_hsspi_spi_init,
	.deinit = qmrom_hsspi_spi_deinit,
	.poll = qmrom_hsspi_spi_poll,
	.read = qmrom_hsspi_spi_read,
	.write = qmrom_hsspi_spi_write,
	.reset = qmrom_hsspi_spi_reset,
	/* disable_irq() and enable_irq() are not implemented for SPI. */
	.wait_for_irq_line = qmrom_hsspi_spi_wait_for_irq_line,
	.raw_transfer = qmrom_hsspi_spi_raw_transfer,
};
