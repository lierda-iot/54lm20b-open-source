/*
 * SPDX-FileCopyrightText: Copyright (c) 2021 Qorvo, Inc.
 * SPDX-License-Identifier: GPL-2.0 OR Apache-2.0
 */

#pragma once

#include "qmrom.h"

/**
 * struct qmrom_ops - QMROM handle operations.
 */
struct qmrom_ops {
	/**
	 * @init: Initialize a QMROM handle.
	 *
	 * **Return:** QMROM handle on success, NULL on failure.
	 */
	struct qmrom_handle *(*init)(struct qmrom_hsspi_handle *hsspi_handle,
				     void *initial_msg, int initial_msg_size);
	/**
	 * @deinit: Deinitialize a QMROM handle.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*deinit)(struct qmrom_handle *handle);

	/**
	 * @flash_firmware: Flash a firmware.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*flash_firmware)(struct qmrom_handle *handle,
			      const struct firmware *fw);
	/**
	 * @flash_debug_cert: Flash a debug certificate.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*flash_debug_cert)(struct qmrom_handle *handle,
				const struct firmware *fw);
	/**
	 * @erase_debug_cert: Erase a debug certificate.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*erase_debug_cert)(struct qmrom_handle *handle);

	/**
	 * @enter_chunk_mode: Enter chunk mode.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*enter_chunk_mode)(struct qmrom_handle *handle);
	/**
	 * @exit_chunk_mode: Exit chunk mode.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*exit_chunk_mode)(struct qmrom_handle *handle);
	/**
	 * @write_chunk: Write a chunk of data.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*write_chunk)(struct qmrom_handle *handle, const char *data,
			   unsigned int size);

	/**
	 * @generate_secrets: Generate secrets.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*generate_secrets)(struct qmrom_handle *handle);
	/**
	 * @load_asset_package: Load an asset package.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*load_asset_package)(struct qmrom_handle *handle,
				  const struct firmware *fw);
	/**
	 * @load_sram_firmware: Load firmware to SRAM.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*load_sram_firmware)(struct qmrom_handle *handle,
				  const struct firmware *fw);
	/**
	 * @run_test_mode: Run test mode.
	 *
	 * **Return:** 0 on success, negative error code on failure.
	 */
	int (*run_test_mode)(struct qmrom_handle *handle);
};

struct qmrom_handle {
	const struct qmrom_ops *ops;
	struct qmrom_hsspi_handle *hsspi_handle;
	bool chunk_mode_active;
	struct qmrom_soc_info soc_info;
};

#ifdef HAVE_QM357XX
extern const struct qmrom_ops qm357xx_c0_ops;
#endif
#ifdef HAVE_QM358XX
extern const struct qmrom_ops qm358xx_a0_ops;
#endif
