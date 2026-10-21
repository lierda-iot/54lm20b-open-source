/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <zephyr/logging/log.h>
#include <getopt.h>
#include <stdlib.h>
#include <unistd.h>
#include <qmrom.h>
#include <qmrom_spi.h>
#include <qmrom_hsspi.h>

LOG_MODULE_REGISTER(main_fwupdate, CONFIG_APP_LOG_LEVEL);

extern const unsigned int qm35_firmware_bin_len;
extern const unsigned char qm35_firmware_bin[];
extern const struct qmrom_spi_ops zephyr_spi_ops;

int main_fwupdate(int argc, char *argv[])
{
	struct qmrom_spi_handle *spi_handle = NULL;
	struct qmrom_hsspi_handle *hsspi_handle = NULL;
	struct qmrom_handle *handle = NULL;
	struct firmware fw;
	int ret, opt, chunk_size = 0, offset = 0;

	getopt_init();
	while ((opt = getopt(argc, argv, "c:")) != -1) {
		switch (opt) {
		case 'c':
			chunk_size = atoi(optarg);
			break;
		default:
			LOG_ERR("Usage: %s [-c chunk_size]", argv[0]);
			return 1;
		}
	}

	if (!qm35_firmware_bin_len) {
		LOG_WRN("Empty firmware binary, flashing aborted. "
			"Make sure to set the CONFIG_QM_FIRMWARE_PATH option.");
		return 1;
	}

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

	if (!chunk_size) {
		LOG_INF("Flashing the device...");
		ret = qmrom_flash_firmware(handle, &fw);
		if (ret) {
			LOG_ERR("Flashing failed with error %d", ret);
		} else {
			LOG_INF("Flashing successful");
		}
	} else {
		LOG_INF("Flashing the device in chunks of %d bytes...",
			chunk_size);
		ret = qmrom_enter_chunk_mode(handle);
		if (ret) {
			LOG_ERR("Entering chunk mode failed with error %d",
				ret);
			goto exit;
		}
		while (offset < fw.size) {
			int to_send = chunk_size;
			if (offset + to_send > fw.size) {
				to_send = fw.size - offset;
			}
			ret = qmrom_write_chunk(handle, fw.data + offset,
						to_send);
			if (ret) {
				LOG_ERR(
				    "Writing chunk at offset %d failed with error %d",
				    offset, ret);
				goto exit;
			}
			offset += to_send;
		}
		LOG_INF("Chunked flashing successful");
		ret = qmrom_exit_chunk_mode(handle);
		if (ret) {
			LOG_ERR("Exiting chunk mode failed with error %d", ret);
		}
	}

	ret = qmrom_reset_device(handle);
	if (ret) {
		LOG_ERR("Resetting device failed with error %d", ret);
	}

exit:
	if (handle) {
		qmrom_deinit(handle);
	}
	if (hsspi_handle) {
		qmrom_hsspi_deinit(hsspi_handle);
	}
	if (spi_handle) {
		qmrom_spi_deinit(spi_handle);
	}
	qmrom_spi_unregister_drivers();
	return ret;
}
