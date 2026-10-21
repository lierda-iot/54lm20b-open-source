/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "drivers/uwb/hsspi.h"
#include <qmrom_spi.h>
#include <qmrom_utils.h>
#include <zephyr/pm/device_runtime.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(qmrom_wrappers, CONFIG_HSSPI_LOG_LEVEL);

static struct qmrom_spi_handle *zephyr_qmrom_spi_init(int device_index,
						      int speed_hz)
{
	const struct device *hsspi_dev = DEVICE_DT_GET(DT_NODELABEL(qm35));
	const struct hsspi_driver_config *config = hsspi_dev->config;
	struct qmrom_spi_handle *handle;
	int ret;

	handle = qmrom_alloc(sizeof(struct qmrom_spi_handle));
	if (!handle) {
		LOG_ERR("Memory allocation failed\n");
		return NULL;
	}
	/* Resume the QM35 device. */
	ret = hsspi_pm_get_device(hsspi_dev);
	if (ret < 0) {
		LOG_ERR("Failed to resume QM35 device: %d", ret);
	}
	/* But disable interrupts because flashing use polling. */
	ret = hsspi_disable_irq(hsspi_dev);
	if (ret < 0) {
		LOG_ERR("Failed to disable QM35 interrupts: %d", ret);
	}
	/* Also resume SPI controller device for all flashing operation. */
	ret = pm_device_runtime_get(config->bus.bus);
	if (ret < 0) {
		LOG_ERR("Failed to resume QM35 SPI controller device: %d", ret);
	}
	return handle;
}

static int zephyr_qmrom_spi_deinit(struct qmrom_spi_handle *handle)
{
	const struct device *hsspi_dev = DEVICE_DT_GET(DT_NODELABEL(qm35));
	const struct hsspi_driver_config *config = hsspi_dev->config;
	int ret;

	/* Suspend QM35 SPI controller device. */
	ret = pm_device_runtime_put(config->bus.bus);
	if (ret < 0)
		LOG_ERR("Failed to suspend QM35 SPI controller device: %d",
			ret);
	/* Re-enable interrupts because QM35 PM suspend assume it is enabled. */
	ret = hsspi_enable_irq(hsspi_dev);
	if (ret < 0)
		LOG_ERR("Failed to enable QM35 interrupts: %d", ret);
	/* Finally, suspend the QM35 device. */
	ret = hsspi_pm_put_device(hsspi_dev);
	if (ret < 0)
		LOG_ERR("Failed to resume QM35 device: %d", ret);
	qmrom_free(handle);
	return 0;
}

static int zephyr_qmrom_spi_transfer(struct qmrom_spi_handle *handle,
				     const void *tx_buf, void *rx_buf,
				     unsigned int size)
{
	const struct device *dev = DEVICE_DT_GET(DT_NODELABEL(qm35));
	const struct hsspi_driver_config *config = dev->config;
	const struct spi_buf rd = {.buf = rx_buf, .len = size};
	const struct spi_buf_set to_rd = {.buffers = &rd, .count = 1};
	const struct spi_buf wr = {.buf = (char *)tx_buf, .len = size};
	const struct spi_buf_set to_wr = {.buffers = &wr, .count = 1};

	int ret = spi_transceive_dt(&config->bus, &to_wr, &to_rd);
	return ret;
}

static int zephyr_qmrom_spi_cs_level(struct qmrom_spi_handle *handle,
				     bool level)
{
	const struct device *dev = DEVICE_DT_GET(DT_NODELABEL(qm35));

	/* Logic is reversed. */
	hsspi_cs_gpio_set(dev, !level);
	return 0;
}

static int zephyr_qmrom_spi_reset_device(struct qmrom_spi_handle *handle)
{
	const struct device *hsspi_dev = DEVICE_DT_GET(DT_NODELABEL(qm35));

	hsspi_reset(hsspi_dev, 0);
	return 0;
}

static int zephyr_qmrom_spi_read_irq_line(struct qmrom_spi_handle *handle)
{
	const struct device *dev = DEVICE_DT_GET(DT_NODELABEL(qm35));
	const struct hsspi_driver_config *config = dev->config;

	int ret = gpio_pin_get_dt(&config->ss_irq);
	return (ret == 1) ? 1 : 0;
}

const struct qmrom_spi_ops zephyr_spi_ops = {
    .name = "zeph_spi",
    .list_devices = NULL,
    .find_device = NULL,
    .init = zephyr_qmrom_spi_init,
    .deinit = zephyr_qmrom_spi_deinit,
    .transfer = zephyr_qmrom_spi_transfer,
    .set_cs_level = zephyr_qmrom_spi_cs_level,
    .reset_device = zephyr_qmrom_spi_reset_device,
    .read_irq_line = zephyr_qmrom_spi_read_irq_line,
    .set_speed = NULL,
};
