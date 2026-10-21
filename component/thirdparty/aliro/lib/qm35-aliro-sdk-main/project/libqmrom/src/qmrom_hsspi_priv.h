/*
 * SPDX-FileCopyrightText: Copyright (c) 2021 Qorvo, Inc.
 * SPDX-License-Identifier: GPL-2.0 OR Apache-2.0
 */

#pragma once

#include "qmrom_hsspi.h"

/**
 * struct qmrom_hsspi_ops - HSSPI handle operations
 */
struct qmrom_hsspi_ops {
	/**
	 * @init: Initialize an HSSPI handle.
	 *
	 * **Return:** HSSPI handle on success, NULL on failure.
	 */
	struct qmrom_hsspi_handle *(*init)(void *init_data);

	/**
	 * @deinit: Deinitialize an HSSPI handle.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*deinit)(struct qmrom_hsspi_handle *handle);

	/**
	 * @poll: Poll an HSSPI handle.
	 *
	 * **Return:** 1 if data is available, 0 on timeout, negative error code
	 * on failure.
	 */
	int (*poll)(struct qmrom_hsspi_handle *handle);
	/**
	 * @read: Read from an HSSPI handle.
	 *
	 * **Return:** Number of bytes read on success, negative error code on
	 * failure.
	 */
	int (*read)(struct qmrom_hsspi_handle *handle, void *buf,
		    unsigned int size);
	/**
	 * @write: Write to an HSSPI handle.
	 *
	 * **Return:** Number of bytes written on success, negative error code
	 * on failure.
	 */
	int (*write)(struct qmrom_hsspi_handle *handle, const void *buf,
		     unsigned int size);
	/**
	 * @reset: Reset an HSSPI handle.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*reset)(struct qmrom_hsspi_handle *handle, bool bootrom);
	/**
	 * @disable_irq: Disable IRQ on an HSSPI handle.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*disable_irq)(struct qmrom_hsspi_handle *handle);
	/**
	 * @enable_irq: Enable IRQ on an HSSPI handle.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*enable_irq)(struct qmrom_hsspi_handle *handle);
	/**
	 * @wait_for_irq_line: Wait for IRQ line on an HSSPI handle.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*wait_for_irq_line)(struct qmrom_hsspi_handle *handle);
	/**
	 * @raw_transfer: Perform a raw transfer on an HSSPI handle.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*raw_transfer)(struct qmrom_hsspi_handle *handle, void *tx_buf,
			    void *rx_buf, unsigned int size);
};

struct qmrom_hsspi_handle {
	const struct qmrom_hsspi_ops *ops;
	int poll_timeout_ms;
	bool irq_disabled;
};

#ifdef HAVE_HSSPI_SPI
extern const struct qmrom_hsspi_ops qmrom_hsspi_spi_ops;
#endif
#ifdef HAVE_HSSPI_UCI
extern const struct qmrom_hsspi_ops qmrom_hsspi_uci_ops;
#endif
