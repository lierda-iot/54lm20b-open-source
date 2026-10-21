/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <app_version.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <cherry/cherry.h>

#include <qmrom.h>
#include <qmrom_spi.h>
#include <qmrom_hsspi.h>

#define DEVICE_READY_TIMEOUT_MS 6000
#define UCI_RESPONSE_TIMEOUT_MS 2000

LOG_MODULE_REGISTER(main, CONFIG_APP_LOG_LEVEL);

extern const unsigned int qm35_firmware_bin_len;
extern const unsigned char qm35_firmware_bin[];
extern const struct qmrom_spi_ops zephyr_spi_ops;

struct flash_app_ctx {
	struct k_sem device_ready_sem;
	struct k_sem device_info_sem;
};

static void core_cb(struct cherry_core_event *event, void *user_data)
{
	struct flash_app_ctx *app_ctx = user_data;

	switch (event->type) {
	case CHERRY_CORE_EVENT_TYPE_DEVICE_STATUS:
		if (event->data.device_status->state ==
		    CHERRY_CORE_DEVICE_STATE_READY) {
			LOG_INF("Device is ready");
			/* Signal that the device is ready. */
			k_sem_give(&app_ctx->device_ready_sem);
		} else {
			LOG_INF("Device state changed: %d",
				event->data.device_status->state);
		}
		break;
	case CHERRY_CORE_EVENT_TYPE_DEVICE_INFO:
		if (event->data.device_info->status_err == CHERRY_ERR_NONE) {
			LOG_INF("Firmware version: %s",
				event->data.device_info->fw_version);
			LOG_INF("Firmware flavor: %s",
				event->data.device_info->flavor);
		} else {
			LOG_ERR("Device info event received with error: %s",
				cherry_err_str(
				    event->data.device_stats->status_err));
		}

		/* Signal that the device info has been received. */
		k_sem_give(&app_ctx->device_info_sem);
		break;
	case CHERRY_CORE_EVENT_TYPE_ERROR:
		LOG_ERR("Cherry core error: %s",
			cherry_err_str(event->data.device_error->status_err));
		break;
	default:
		LOG_DBG("Unhandled event: %d", event->type);
	}

	/* Free allocated event. */
	cherry_core_event_free(event);
}

int update_firmware(void)
{
	struct qmrom_spi_handle *spi_handle = NULL;
	struct qmrom_hsspi_handle *hsspi_handle = NULL;
	struct qmrom_handle *handle = NULL;
	struct firmware fw;
	int ret, reset_ret;

	fw.size = qm35_firmware_bin_len;
	fw.data = qm35_firmware_bin;

	ret = qmrom_spi_register_driver(&zephyr_spi_ops);
	if (ret) {
		LOG_ERR("Failed to register zephyr SPI driver: %d", ret);
		return ret;
	}
	spi_handle = qmrom_spi_init(0, 0, 0);
	if (!spi_handle) {
		LOG_ERR("Couldn't initialize SPI interface");
		ret = 1;
		goto exit;
	}
	hsspi_handle = qmrom_hsspi_init(QMROM_HSSPI_SPI, spi_handle);
	if (!hsspi_handle) {
		LOG_ERR("Couldn't initialize HSSPI interface");
		ret = 1;
		goto exit;
	}
	handle = qmrom_init(hsspi_handle);
	if (!handle) {
		LOG_ERR("Couldn't initialize QMROM handle");
		ret = 1;
		goto exit;
	}

	LOG_INF("Flashing the device...");
	ret = qmrom_flash_firmware(handle, &fw);
	if (ret)
		LOG_ERR("Flashing failed with error %d", ret);
	else
		LOG_INF("Flashing successful");

	LOG_INF("Resetting the device...");
	reset_ret = qmrom_reset_device(handle);
	if (reset_ret)
		LOG_ERR("Resetting device failed with error %d", reset_ret);
	else
		LOG_INF("Reset successful");
	if (!ret)
		ret = reset_ret;

exit:
	if (handle)
		qmrom_deinit(handle);
	if (hsspi_handle)
		qmrom_hsspi_deinit(hsspi_handle);
	if (spi_handle)
		qmrom_spi_deinit(spi_handle);
	qmrom_spi_unregister_drivers();
	return ret;
}

int main(void)
{
	struct cherry *cherry_ctx;
	struct flash_app_ctx app_ctx;
	enum cherry_err err = CHERRY_ERR_NONE;
	int ret;

	LOG_INF("Zephyr UWB Example Application %s",
		STRINGIFY(APP_BUILD_VERSION));

	k_sem_init(&app_ctx.device_ready_sem, 0, 1);
	k_sem_init(&app_ctx.device_info_sem, 0, 1);

	cherry_ctx = cherry_create("/dev/uci0", &core_cb, &app_ctx);
	if (!cherry_ctx) {
		LOG_ERR("Failed to create Cherry context");
		return -1;
	}

	cherry_set_log_level(cherry_ctx, CHERRY_LOG_LEVEL_WARN,
			     CHERRY_LOG_MODULE_ALL);

	/* Wait for the device to become ready. */
	ret = k_sem_take(&app_ctx.device_ready_sem,
			 K_MSEC(DEVICE_READY_TIMEOUT_MS));
	if (ret)
		LOG_ERR("Timed out waiting for device to become ready");

	/* Get device info. */
	err = cherry_get_device_info(cherry_ctx);
	if (err != CHERRY_ERR_NONE) {
		LOG_ERR("Failed to get device info: %s", cherry_err_str(err));
		goto exit;
	}

	/* Wait for the device info to be received. */
	ret = k_sem_take(&app_ctx.device_info_sem,
			 K_MSEC(UCI_RESPONSE_TIMEOUT_MS));
	if (ret)
		LOG_ERR("Timed out waiting for device info");

	/* Update firmware. */
	if (!qm35_firmware_bin_len) {
		LOG_WRN("Empty firmware binary, flashing aborted. "
			"Make sure to set the CONFIG_QM_FIRMWARE_PATH option.");
		goto exit;
	}

	update_firmware();

	/*
	 * QM35 is reset at the end of the firmware update, wait for it to
	 * become ready again.
	 */
	ret = k_sem_take(&app_ctx.device_ready_sem,
			 K_MSEC(DEVICE_READY_TIMEOUT_MS));
	if (ret)
		LOG_ERR("Timed out waiting for device to become ready");

	/* Get device info again. */
	err = cherry_get_device_info(cherry_ctx);
	if (err != CHERRY_ERR_NONE) {
		LOG_ERR("Failed to get device info: %s", cherry_err_str(err));
		goto exit;
	}

	/* Wait for the device info to be received. */
	ret = k_sem_take(&app_ctx.device_info_sem,
			 K_MSEC(UCI_RESPONSE_TIMEOUT_MS));
	if (ret)
		LOG_ERR("Timed out waiting for device info");

exit:
	cherry_destroy_sync(cherry_ctx);
	return err != CHERRY_ERR_NONE;
}
