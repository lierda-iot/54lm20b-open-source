/*
 * SPDX-FileCopyrightText: Copyright (c) 2021 Qorvo, Inc.
 * SPDX-License-Identifier: GPL-2.0 OR Apache-2.0
 */

#include <errno.h>
#include <stddef.h>
#include <string.h>

#include "qmrom_log.h"
#include "qmrom_spi.h"
#include "qmrom_utils.h"

#define QMROM_SPI_DRIVERS_MAX 10
static const struct qmrom_spi_ops *qmrom_spi_drivers[QMROM_SPI_DRIVERS_MAX];
static int qmrom_spi_driver_count;

/**
 * qmrom_spi_register_driver() - Register a SPI driver.
 * @ops: SPI operations.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_spi_register_driver(const struct qmrom_spi_ops *ops)
{
	if (!ops || !ops->name[0])
		return -EINVAL;

	if (qmrom_spi_driver_count >= QMROM_SPI_DRIVERS_MAX) {
		LOG_ERR("No space left to register SPI driver %s\n", ops->name);
		return -ENOMEM;
	}

	qmrom_spi_drivers[qmrom_spi_driver_count++] = ops;
	return 0;
}

/**
 * qmrom_spi_unregister_drivers() - Unregister all SPI drivers.
 */
void qmrom_spi_unregister_drivers(void)
{
	qmrom_spi_driver_count = 0;
}

/**
 * qmrom_spi_list_devices() - List available SPI devices.
 * @driver_index: SPI driver index for which to list devices, or a negative
 *                value to list devices for all drivers.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_spi_list_devices(int driver_index)
{
	int i, ret;

	if (driver_index >= qmrom_spi_driver_count)
		return -EINVAL;

	if (driver_index >= 0) {
		if (!qmrom_spi_drivers[driver_index]->list_devices)
			return -EOPNOTSUPP;
		return qmrom_spi_drivers[driver_index]->list_devices();
	}

	LOG_INFO("Registered SPI drivers: %d\n", qmrom_spi_driver_count);
	for (i = 0; i < qmrom_spi_driver_count; i++) {
		LOG_INFO("\nDriver %d: %s\n", i, qmrom_spi_drivers[i]->name);
		if (!qmrom_spi_drivers[i]->list_devices)
			return -EOPNOTSUPP;
		ret = qmrom_spi_drivers[i]->list_devices();
		if (ret)
			return ret;
	}

	return 0;
}

/**
 * qmrom_spi_find_driver() - Find a SPI driver by name.
 * @name: Driver name.
 *
 * Return: Driver index on success, negative error code on failure.
 */
int qmrom_spi_find_driver(const char *name)
{
	int i;

	for (i = 0; i < qmrom_spi_driver_count; i++) {
		if (!strncmp(qmrom_spi_drivers[i]->name, name,
			     QMROM_SPI_OPS_NAME_LEN))
			return i;
	}

	return -EINVAL;
}

/**
 * qmrom_spi_find_device() - Find a SPI device by serial.
 * @driver_index: SPI driver index for which to search for device, or a negative
 *                value to search for device for all drivers.
 * @serial: Device serial.
 *
 * When the function is called with a negative @driver_index, it will be updated
 * with the driver index for which the device was found.
 *
 * Return: Device index on success, negative error code on failure.
 */
int qmrom_spi_find_device(int *driver_index, const char *serial)
{
	int i, ret;

	if (*driver_index >= (int)qmrom_spi_driver_count)
		return -EINVAL;

	if (*driver_index >= 0) {
		if (!qmrom_spi_drivers[*driver_index]->find_device)
			return -EOPNOTSUPP;
		return qmrom_spi_drivers[*driver_index]->find_device(serial);
	}

	for (i = 0; i < qmrom_spi_driver_count; i++) {
		if (!qmrom_spi_drivers[i]->find_device)
			return -EOPNOTSUPP;
		ret = qmrom_spi_drivers[i]->find_device(serial);
		if (ret >= 0) {
			*driver_index = i;
			return ret;
		}
	}

	return -ENODEV;
}

/**
 * qmrom_spi_init() - Initialize a SPI handle.
 * @driver_index: SPI driver index.
 * @device_index: SPI device index.
 * @speed_hz: SPI speed in Hz.
 *
 * Return: SPI handle on success, NULL on failure.
 */
struct qmrom_spi_handle *qmrom_spi_init(int driver_index, int device_index,
					int speed_hz)
{
	struct qmrom_spi_handle *handle;

	if (driver_index < 0 || driver_index >= qmrom_spi_driver_count ||
	    !qmrom_spi_drivers[driver_index]->init)
		return NULL;

	handle = qmrom_spi_drivers[driver_index]->init(device_index, speed_hz);
	if (handle)
		handle->ops = qmrom_spi_drivers[driver_index];

	return handle;
}

/**
 * qmrom_spi_deinit() - Deinitialize a SPI handle.
 * @handle: SPI handle.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_spi_deinit(struct qmrom_spi_handle *handle)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->deinit)
		return -EOPNOTSUPP;

	return handle->ops->deinit(handle);
}

/**
 * qmrom_spi_ignore_irq_line() - Ignore the IRQ line.
 * @handle: SPI handle.
 * @ignore: Ignore flag.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_spi_ignore_irq_line(struct qmrom_spi_handle *handle, bool ignore)
{
	if (!handle)
		return -EINVAL;

	handle->ignore_irq_line = ignore;
	return 0;
}

/**
 * qmrom_spi_transfer() - Perform a SPI transfer.
 * @handle: SPI handle.
 * @tx_buf: Transmit buffer.
 * @rx_buf: Receive buffer.
 * @size: Transfer size in bytes.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_spi_transfer(struct qmrom_spi_handle *handle, const void *tx_buf,
		       void *rx_buf, unsigned int size)
{
	if (!handle || !handle->ops || !tx_buf || !rx_buf || !size)
		return -EINVAL;
	if (!handle->ops->transfer)
		return -EOPNOTSUPP;

	return handle->ops->transfer(handle, tx_buf, rx_buf, size);
}

/**
 * qmrom_spi_set_cs_level() - Set the CS level.
 * @handle: SPI handle.
 * @level: CS level.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_spi_set_cs_level(struct qmrom_spi_handle *handle, bool level)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->set_cs_level)
		return -EOPNOTSUPP;

	return handle->ops->set_cs_level(handle, level);
}

/**
 * qmrom_spi_reset_device() - Reset the device.
 * @handle: SPI handle.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_spi_reset_device(struct qmrom_spi_handle *handle)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->reset_device)
		return -EOPNOTSUPP;

	return handle->ops->reset_device(handle);
}

/**
 * qmrom_spi_wait_for_irq_line() - Wait for the IRQ line.
 * @handle: SPI handle.
 * @timeout_ms: Timeout in milliseconds.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_spi_wait_for_irq_line(struct qmrom_spi_handle *handle, int timeout_ms)
{
	qmrom_time start_time;
	int ret, current_ms;

	if (!handle || !handle->ops)
		return -EINVAL;

	/* IRQ line is disabled, use timeout as delay instead. */
	if (handle->ignore_irq_line) {
		qmrom_msleep(timeout_ms);
		return 0;
	}

	/* If a device-specific implementation exists, use it. */
	if (handle->ops->wait_for_irq_line)
		return handle->ops->wait_for_irq_line(handle, timeout_ms);

	/* Otherwise, provide a generic implementation. */
	start_time = qmrom_time_get();
	do {
		qmrom_usleep(100);
		ret = qmrom_spi_read_irq_line(handle);
		if (ret < 0)
			return ret;
		current_ms =
			qmrom_time_div(qmrom_time_to_ns(qmrom_time_sub(
					       qmrom_time_get(), start_time)),
				       1000000);
	} while (current_ms < timeout_ms && !ret);
	return ret ? 0 : SPI_ERR_IRQ_LINE_TIMEOUT;
}

/**
 * qmrom_spi_read_irq_line() - Read the IRQ line.
 * @handle: SPI handle.
 *
 * Return: IRQ line state on success, negative error code on failure.
 */
int qmrom_spi_read_irq_line(struct qmrom_spi_handle *handle)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->read_irq_line)
		return -EOPNOTSUPP;

	/* IRQ line is disabled, assume always high. */
	if (handle->ignore_irq_line)
		return 1;

	return handle->ops->read_irq_line(handle);
}

/**
 * qmrom_spi_set_speed() - Set the SPI speed.
 * @handle: SPI handle.
 * @speed_hz: SPI speed in Hz.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_spi_set_speed(struct qmrom_spi_handle *handle, int speed_hz)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->set_speed)
		return -EOPNOTSUPP;

	return handle->ops->set_speed(handle, speed_hz);
}
