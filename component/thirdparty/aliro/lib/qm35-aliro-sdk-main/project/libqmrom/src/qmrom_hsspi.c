/*
 * SPDX-FileCopyrightText: Copyright (c) 2021 Qorvo, Inc.
 * SPDX-License-Identifier: GPL-2.0 OR Apache-2.0
 */

#include <errno.h>
#include <stddef.h>

#include "qmrom_hsspi.h"

#include "qmrom_hsspi_priv.h"

/**
 * qmrom_hsspi_init() - Initialize an HSSPI handle.
 * @type: Type of HSSPI implementation.
 * @init_data: Initialization data.
 *
 * Return: HSSPI handle on success, NULL on failure.
 */
struct qmrom_hsspi_handle *qmrom_hsspi_init(enum qmrom_hsspi_type type,
					    void *init_data)
{
	const struct qmrom_hsspi_ops *ops = NULL;

	switch (type) {
#ifdef HAVE_HSSPI_SPI
	case QMROM_HSSPI_SPI:
		ops = &qmrom_hsspi_spi_ops;
		break;
#endif
#ifdef HAVE_HSSPI_UCI
	case QMROM_HSSPI_UCI:
		ops = &qmrom_hsspi_uci_ops;
		break;
#endif
	default:
		return NULL;
	}

	if (!ops || !ops->init)
		return NULL;

	return ops->init(init_data);
}

/**
 * qmrom_hsspi_deinit() - Deinitialize an HSSPI handle.
 * @handle: HSSPI handle.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_hsspi_deinit(struct qmrom_hsspi_handle *handle)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->deinit)
		return -EOPNOTSUPP;

	return handle->ops->deinit(handle);
}

/**
 * qmrom_hsspi_set_poll_timeout() - Set the poll timeout of an HSSPI handle.
 * @handle: HSSPI handle.
 * @timeout_ms: Timeout in milliseconds.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_hsspi_set_poll_timeout(struct qmrom_hsspi_handle *handle,
				 int timeout_ms)
{
	if (!handle)
		return -EINVAL;

	handle->poll_timeout_ms = timeout_ms;
	return 0;
}

/**
 * qmrom_hsspi_get_poll_timeout() - Get the poll timeout of an HSSPI handle.
 * @handle: HSSPI handle.
 *
 * Return: Poll timeout in milliseconds.
 */
int qmrom_hsspi_get_poll_timeout(struct qmrom_hsspi_handle *handle)
{
	if (!handle)
		return -EINVAL;

	return handle->poll_timeout_ms ?: HSSPI_DEFAULT_POLL_TIMEOUT_MS;
}

/**
 * qmrom_hsspi_poll() - Poll an HSSPI handle.
 * @handle: HSSPI handle.
 *
 * Return: 1 if data is available, 0 on timeout, negative error code on failure.
 */
int qmrom_hsspi_poll(struct qmrom_hsspi_handle *handle)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->poll)
		return -EOPNOTSUPP;

	return handle->ops->poll(handle);
}

/**
 * qmrom_hsspi_read() - Read from an HSSPI handle.
 * @handle: HSSPI handle.
 * @buf: Buffer to read into.
 * @size: Size of the buffer.
 *
 * Return: Number of bytes read on success, negative error code on failure.
 */
int qmrom_hsspi_read(struct qmrom_hsspi_handle *handle, void *buf,
		     unsigned int size)
{
	if (!handle || !handle->ops || !buf || !size)
		return -EINVAL;
	if (!handle->ops->read)
		return -EOPNOTSUPP;

	return handle->ops->read(handle, buf, size);
}

/**
 * qmrom_hsspi_write() - Write to an HSSPI handle.
 * @handle: HSSPI handle.
 * @buf: Buffer to write from.
 * @size: Size of the buffer.
 *
 * Return: Number of bytes written on success, negative error code on failure.
 */
int qmrom_hsspi_write(struct qmrom_hsspi_handle *handle, const void *buf,
		      unsigned int size)
{
	if (!handle || !handle->ops || !buf || !size)
		return -EINVAL;
	if (!handle->ops->write)
		return -EOPNOTSUPP;

	return handle->ops->write(handle, buf, size);
}

/**
 * qmrom_hsspi_reset() - Reset an HSSPI handle.
 * @handle: HSSPI handle.
 * @bootrom: Reset to bootrom.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_hsspi_reset(struct qmrom_hsspi_handle *handle, bool bootrom)
{
	int ret;

	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->reset)
		return -EOPNOTSUPP;

	ret = handle->ops->reset(handle, bootrom);

	/* Re-enable IRQ after a reset, to restore normal behavior. */
	if (handle->irq_disabled) {
		handle->irq_disabled = false;
		qmrom_hsspi_enable_irq(handle);
	}

	return ret;
}

/**
 * qmrom_hsspi_disable_irq() - Disable IRQ on an HSSPI handle.
 * @handle: HSSPI handle.
 *
 * Context: This function may be used to communicate with the QM357xx firmware
 * updater, as it does not comply with the HSSPI STC protocol.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_hsspi_disable_irq(struct qmrom_hsspi_handle *handle)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->disable_irq)
		return -EOPNOTSUPP;

	if (!handle->irq_disabled) {
		handle->irq_disabled = true;
		return handle->ops->disable_irq(handle);
	}

	return 0;
}

/**
 * qmrom_hsspi_enable_irq() - Enable IRQ on an HSSPI handle.
 * @handle: HSSPI handle.
 *
 * Context: This function may be used to communicate with the QM357xx firmware
 * updater, as it does not comply with the HSSPI STC protocol.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_hsspi_enable_irq(struct qmrom_hsspi_handle *handle)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->enable_irq)
		return -EOPNOTSUPP;

	if (handle->irq_disabled) {
		handle->irq_disabled = false;
		return handle->ops->enable_irq(handle);
	}

	return 0;
}

/**
 * qmrom_hsspi_wait_for_irq_line() - Wait for IRQ line on an HSSPI handle.
 * @handle: HSSPI handle.
 *
 * Context: This function may be used to communicate with the QM357xx firmware
 * updater, as it does not comply with the HSSPI STC protocol.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_hsspi_wait_for_irq_line(struct qmrom_hsspi_handle *handle)
{
	if (!handle || !handle->ops)
		return -EINVAL;
	if (!handle->ops->wait_for_irq_line)
		return -EOPNOTSUPP;

	return handle->ops->wait_for_irq_line(handle);
}

/**
 * qmrom_hsspi_raw_transfer() - Perform a raw transfer on an HSSPI handle.
 * @handle: HSSPI handle.
 * @tx_buf: Buffer to write from.
 * @rx_buf: Buffer to read into.
 * @size: Size of the buffer.
 *
 * Context: This function may be used to communicate with the QM357xx firmware
 * updater, as it does not comply with the HSSPI STC protocol.
 *
 * Return: 0 on success, negative error code on failure.
 */
int qmrom_hsspi_raw_transfer(struct qmrom_hsspi_handle *handle, void *tx_buf,
			     void *rx_buf, unsigned int size)
{
	if (!handle || !handle->ops || !tx_buf || !rx_buf || !size)
		return -EINVAL;
	if (!handle->ops->raw_transfer)
		return -EOPNOTSUPP;

	return handle->ops->raw_transfer(handle, tx_buf, rx_buf, size);
}
