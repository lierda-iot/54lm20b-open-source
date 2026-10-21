/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: GPL-2.0 OR Apache-2.0
 */

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "qmrom.h"
#include "qmrom_hsspi.h"
#include "qmrom_log.h"
#include "qmrom_utils.h"

/**
 * qmrom_load_firmware() - Load firmware from file.
 * @path: Firmware file path.
 *
 * Return: A pointer to the firmware structure on success, else NULL.
 */
struct firmware *qmrom_load_firmware(const char *path)
{
	FILE *file;
	struct firmware *fw;
	size_t size;

	file = fopen(path, "rb");
	if (!file) {
		LOG_ERR("Couldn't open file %s: %s\n", path, strerror(errno));
		return NULL;
	}

	fw = qmrom_alloc(sizeof(struct firmware));
	if (!fw) {
		LOG_ERR("Couldn't allocate memory for firmware\n");
		goto error;
	}

	fseek(file, 0, SEEK_END);
	size = ftell(file);
	rewind(file);

	fw->data = qmrom_alloc(size);
	if (!fw->data) {
		LOG_ERR("Couldn't allocate memory for firmware data\n");
		qmrom_free(fw);
		fw = NULL;
		goto error;
	}

	fw->size = fread((void *)fw->data, 1, size, file);
	if (fw->size != size) {
		LOG_ERR("Couldn't read firmware from file %s: %s\n", path,
			strerror(errno));
		qmrom_free((void *)fw->data);
		qmrom_free(fw);
		fw = NULL;
	}

error:
	fclose(file);
	return fw;
}

#ifdef HAVE_HSSPI_UCI
/**
 * qmrom_update_firmware_uci_helper() - Helper function to update firmware over UCI char dev.
 * @name: Firmware file path.
 *
 * This functions allows to update the firmware in a single call.
 *
 * Return: 0 on success, else a negative error code.
 */
int qmrom_update_firmware_uci_helper(char *name)
{
	struct firmware *fw = NULL;
	struct qmrom_hsspi_handle *qmrom_hsspi_hnd = NULL;
	struct qmrom_handle *qmrom_hnd = NULL;
	int ret, reset_ret;

	fw = qmrom_load_firmware(name);
	if (!fw)
		return -EINVAL;

	qmrom_hsspi_hnd = qmrom_hsspi_init(QMROM_HSSPI_UCI, NULL);
	if (!qmrom_hsspi_hnd) {
		ret = -ENOMEM;
		goto error;
	}

	qmrom_hnd = qmrom_init(qmrom_hsspi_hnd);
	if (!qmrom_hnd) {
		ret = -ENOMEM;
		goto error;
	}

	ret = qmrom_flash_firmware(qmrom_hnd, fw);

error:
	reset_ret = qmrom_hsspi_reset(qmrom_hsspi_hnd, false);
	if (!ret)
		ret = reset_ret;

	if (qmrom_hnd)
		qmrom_deinit(qmrom_hnd);
	if (qmrom_hsspi_hnd)
		qmrom_hsspi_deinit(qmrom_hsspi_hnd);

	qmrom_free((void *)fw->data);
	qmrom_free(fw);

	return ret;
}
#endif
