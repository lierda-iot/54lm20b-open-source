/*
 * SPDX-FileCopyrightText: Copyright (c) 2021 Qorvo, Inc.
 * SPDX-License-Identifier: GPL-2.0 OR Apache-2.0
 */

#include <errno.h>
#include <stddef.h>
#include <stdlib.h>

#include "qmrom.h"
#include "qmrom_hsspi.h"
#include "qmrom_log.h"

#include "qmrom_priv.h"

#define HSSPI_INITIAL_MSG_MAX_SIZE 12

#ifdef USE_MOCK
int qmrom_hsspi_poll_mock(struct qmrom_hsspi_handle *handle);
#define qmrom_hsspi_poll(h) qmrom_hsspi_poll_mock(h)
int qmrom_hsspi_read_mock(struct qmrom_hsspi_handle *handle, void *buf,
			  unsigned int size);
#define qmrom_hsspi_read(h, b, s) qmrom_hsspi_read_mock(h, b, s)
int qmrom_hsspi_reset_mock(struct qmrom_hsspi_handle *handle, bool bootrom);
#define qmrom_hsspi_reset(h, b) qmrom_hsspi_reset_mock(h, b)
#endif

static const struct qmrom_ops *qmrom_ops_list[] = {
#ifdef HAVE_QM358XX
	&qm358xx_a0_ops,
#endif
#ifdef HAVE_QM357XX
	&qm357xx_c0_ops,
#endif
	NULL
};

/**
 * qmrom_init() - Initialize a QMROM handle.
 * @hsspi_handle: HSSPI handle.
 *
 * Return: QMROM handle on success, NULL on failure.
 */
struct qmrom_handle *qmrom_init(struct qmrom_hsspi_handle *hsspi_handle)
{
	char initial_msg[HSSPI_INITIAL_MSG_MAX_SIZE];
	const struct qmrom_ops **ops;
	int ret;

	if (!hsspi_handle)
		return NULL;

	qmrom_hsspi_reset(hsspi_handle, true);

	ret = qmrom_hsspi_poll(hsspi_handle);
	if (ret < 1) {
		LOG_ERR("Failed to poll HSSPI: %d\n", ret);
		return NULL;
	}

	ret = qmrom_hsspi_read(hsspi_handle, initial_msg, sizeof(initial_msg));
	if (ret < 0) {
		LOG_ERR("Failed to read initial message: %d\n", ret);
		return NULL;
	}

	for (ops = qmrom_ops_list; *ops; ops++) {
		struct qmrom_handle *handle;

		handle = (*ops)->init(hsspi_handle, initial_msg, ret);
		if (handle)
			return handle;
	}

	LOG_ERR("Unknown device\n");
	return NULL;
}

/**
 * qmrom_deinit() - Deinitialize a QMROM handle.
 * @handle: QMROM handle.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_deinit(struct qmrom_handle *handle)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->deinit)
		return -EOPNOTSUPP;

	return handle->ops->deinit(handle);
}

/**
 * qmrom_get_device_info() - Get device information.
 * @handle: QMROM handle.
 *
 * Return: Device information on success, NULL on failure.
 */
struct qmrom_soc_info *qmrom_get_device_info(struct qmrom_handle *handle)
{
	if (!handle)
		return NULL;

	return &handle->soc_info;
}

/**
 * qmrom_reset_device() - Reset the device.
 * @handle: QMROM handle.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_reset_device(struct qmrom_handle *handle)
{
	if (!handle)
		return -EINVAL;
	if (handle->chunk_mode_active)
		return -EBUSY;

	return qmrom_hsspi_reset(handle->hsspi_handle, false);
}

/**
 * qmrom_flash_firmware() - Flash a firmware.
 * @handle: QMROM handle.
 * @fw: Firmware to flash.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_flash_firmware(struct qmrom_handle *handle, const struct firmware *fw)
{
	if (!handle || !handle->ops || !fw)
		return -EINVAL;
	if (!handle->ops->flash_firmware)
		return -EOPNOTSUPP;
	if (handle->chunk_mode_active)
		return -EBUSY;

	return handle->ops->flash_firmware(handle, fw);
}

/**
 * qmrom_flash_debug_cert() - Flash a debug certificate.
 * @handle: QMROM handle.
 * @fw: Debug certificate to flash.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_flash_debug_cert(struct qmrom_handle *handle,
			   const struct firmware *fw)
{
	if (!handle || !handle->ops || !fw)
		return -EINVAL;
	if (!handle->ops->flash_debug_cert)
		return -EOPNOTSUPP;
	if (handle->chunk_mode_active)
		return -EBUSY;

	return handle->ops->flash_debug_cert(handle, fw);
}

/**
 * qmrom_erase_debug_cert() - Erase the debug certificate.
 * @handle: QMROM handle.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_erase_debug_cert(struct qmrom_handle *handle)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->erase_debug_cert)
		return -EOPNOTSUPP;
	if (handle->chunk_mode_active)
		return -EBUSY;

	return handle->ops->erase_debug_cert(handle);
}

/**
 * qmrom_enter_chunk_mode() - Enter chunk mode.
 * @handle: QMROM handle.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_enter_chunk_mode(struct qmrom_handle *handle)
{
	int ret;

	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->enter_chunk_mode)
		return -EOPNOTSUPP;
	if (handle->chunk_mode_active)
		return -EBUSY;

	ret = handle->ops->enter_chunk_mode(handle);
	if (ret == 0)
		handle->chunk_mode_active = true;

	return ret;
}

/**
 * qmrom_exit_chunk_mode() - Exit chunk mode.
 * @handle: QMROM handle.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_exit_chunk_mode(struct qmrom_handle *handle)
{
	int ret;

	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->exit_chunk_mode)
		return -EOPNOTSUPP;
	if (!handle->chunk_mode_active)
		return -EBUSY;

	ret = handle->ops->exit_chunk_mode(handle);
	if (ret == 0)
		handle->chunk_mode_active = false;

	return ret;
}

/**
 * qmrom_is_chunk_mode_active() - Check if chunk mode is active.
 * @handle: QMROM handle.
 *
 * Return: true if chunk mode is active, false otherwise.
 */
bool qmrom_is_chunk_mode_active(struct qmrom_handle *handle)
{
	if (!handle)
		return false;

	return handle->chunk_mode_active;
}
/**
 * qmrom_write_chunk() - Write a chunk of data.
 * @handle: QMROM handle.
 * @data: Data to write.
 * @size: Size of data to write.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_write_chunk(struct qmrom_handle *handle, const char *data,
		      unsigned int size)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->write_chunk)
		return -EOPNOTSUPP;
	if (!handle->chunk_mode_active)
		return -EBUSY;

	return handle->ops->write_chunk(handle, data, size);
}

/**
 * qmrom_generate_secrets() - Generate secrets.
 * @handle: QMROM handle.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_generate_secrets(struct qmrom_handle *handle)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->generate_secrets)
		return -EOPNOTSUPP;
	if (handle->chunk_mode_active)
		return -EBUSY;

	return handle->ops->generate_secrets(handle);
}

/**
 * qmrom_load_asset_package() - Load asset package.
 * @handle: QMROM handle.
 * @fw: Asset package to load.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_load_asset_package(struct qmrom_handle *handle,
			     const struct firmware *fw)
{
	if (!handle || !handle->ops || !fw)
		return -EINVAL;
	if (!handle->ops->load_asset_package)
		return -EOPNOTSUPP;
	if (handle->chunk_mode_active)
		return -EBUSY;

	return handle->ops->load_asset_package(handle, fw);
}

/**
 * qmrom_load_sram_firmware() - Load firmware to SRAM.
 * @handle: QMROM handle.
 * @fw: Firmware to load to SRAM.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_load_sram_firmware(struct qmrom_handle *handle,
			     const struct firmware *fw)
{
	if (!handle || !handle->ops || !fw)
		return -EINVAL;
	if (!handle->ops->load_sram_firmware)
		return -EOPNOTSUPP;
	if (handle->chunk_mode_active)
		return -EBUSY;

	return handle->ops->load_sram_firmware(handle, fw);
}

/**
 * qmrom_run_test_mode() - Run test mode.
 * @handle: QMROM handle.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_run_test_mode(struct qmrom_handle *handle)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->run_test_mode)
		return -EOPNOTSUPP;
	if (handle->chunk_mode_active)
		return -EBUSY;

	return handle->ops->run_test_mode(handle);
}
