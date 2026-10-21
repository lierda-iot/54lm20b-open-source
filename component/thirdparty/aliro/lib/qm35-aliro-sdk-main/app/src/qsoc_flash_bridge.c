/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <zephyr/logging/log.h>
#include <zephyr/shell/shell.h>
#include <zephyr/shell/shell_uart.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/pm/device_runtime.h>
#include <drivers/uwb/hsspi.h>

#include "shell_utils.h"

LOG_MODULE_REGISTER(qsoc_flash_bridge, CONFIG_APP_LOG_LEVEL);

#define FRAME_DELIMITER 0x7e
#define ESCAPE_CHARACTER 0x7d
#define ESCAPED_FRAME_DELIMITER 0x5e
#define ESCAPED_ESCAPE_CHARACTER 0x5d

#define CMD_NOP 0x01
#define CMD_EXIT_FLASH_MODE 0x02
#define CMD_TRANSFER 0x03
#define CMD_SET_CS 0x04
#define CMD_RESET 0x05
#define CMD_READ_IRQ 0x06

#define SERIAL_BUF_SIZE 4096

struct qsoc_flash_bridge_ctx {
	struct k_work bridge_init_work;
	struct k_work bridge_exit_work;
	struct k_work rx_process_work;
	const struct device *uart_dev;
	const struct device *hsspi_dev;
	const struct hsspi_driver_config *hsspi_config;
	const struct shell *shell;
	uint8_t *uart_rx_buf;
	uint8_t *uart_tx_buf;
	int uart_rx_buf_pos;
	int uart_rx_buf_len;
	int uart_tx_buf_pos;
	int uart_tx_buf_len;
	bool delimiter_received;
	int empty_cmd_count;
};

static void qsoc_flash_bridge_exit(struct qsoc_flash_bridge_ctx *ctx);

/**
 * @brief Escape data for transmission over an UART.
 *
 * @param out_buf Pointer to the buffer to store the escaped data.
 * @param out_size Size of the output buffer.
 * @param out_offset Start position in the output buffer.
 * @param buf Pointer to the data to be escaped.
 * @param len Length of the data.
 *
 * @return Number of bytes written on success, negative error code on failure.
 */
static int uart_escape(uint8_t *out_buf, unsigned int out_size,
		       unsigned int out_offset, const uint8_t *buf,
		       unsigned int len)
{
	bool in_place = buf >= out_buf && buf < out_buf + out_size;
	unsigned int in_offset = buf - out_buf;
	int i, o;

	/*
	 * When escaping data in place, make sure that the output cursor does
	 * not catch up with the input cursor.
	 */
	for (i = 0, o = out_offset;
	     i < len && o < out_size && (!in_place || o <= i + in_offset);
	     i++, o++) {
		if (buf[i] == FRAME_DELIMITER) {
			out_buf[o++] = ESCAPE_CHARACTER;
			if (o >= out_size || (in_place && o > i + in_offset))
				return -ENOMEM;
			out_buf[o] = ESCAPED_FRAME_DELIMITER;
		} else if (buf[i] == ESCAPE_CHARACTER) {
			out_buf[o++] = ESCAPE_CHARACTER;
			if (o >= out_size || (in_place && o > i + in_offset))
				return -ENOMEM;
			out_buf[o] = ESCAPED_ESCAPE_CHARACTER;
		} else {
			out_buf[o] = buf[i];
		}
	}
	/*
	 * If the loop exits before reaching the end of the data, it means that
	 * the output buffer is too small.
	 */
	if (i < len)
		return -ENOMEM;

	return o - out_offset;
}

/**
 * @brief Unescape data received from an UART.
 *
 * @param buf Pointer to the data to be unescaped.
 * @param len Length of the data.
 *
 * @return Number of bytes written on success, negative error code on failure.
 */
static int uart_unescape(uint8_t *buf, unsigned int len)
{
	int i, j;

	for (i = 0, j = 0; i < len; i++, j++) {
		if (buf[i] == ESCAPE_CHARACTER) {
			i++;
			if (buf[i] == ESCAPED_FRAME_DELIMITER)
				buf[j] = FRAME_DELIMITER;
			else if (buf[i] == ESCAPED_ESCAPE_CHARACTER)
				buf[j] = ESCAPE_CHARACTER;
			else
				return -EPROTO;
		} else if (buf[i] == FRAME_DELIMITER) {
			return -EPROTO;
		} else {
			buf[j] = buf[i];
		}
	}

	return j;
}

static int uart_send_resp(struct qsoc_flash_bridge_ctx *ctx, const uint8_t cmd,
			  const uint8_t status, const uint8_t *payload,
			  const int payload_len)
{
	uint8_t header[4] = {cmd, (payload_len + 1) & 0xff,
			     (payload_len + 1) >> 8 & 0xff, status};
	int len = 0, ret;

	/* Start with a frame delimiter. */
	if (len >= SERIAL_BUF_SIZE) {
		LOG_ERR("Buffer overflow: %d", len);
		return -1;
	}
	ctx->uart_tx_buf[len++] = FRAME_DELIMITER;

	/* Add the frame header next. */
	ret = uart_escape(ctx->uart_tx_buf, SERIAL_BUF_SIZE, len, header,
			  sizeof(header));
	if (ret < 0) {
		LOG_ERR("Failed to escape header: %d", ret);
		return ret;
	}
	len += ret;

	/* Add the payload, if any. */
	if (payload && payload_len) {
		ret = uart_escape(ctx->uart_tx_buf, SERIAL_BUF_SIZE, len,
				  payload, payload_len);
		if (ret < 0) {
			LOG_ERR("Failed to escape payload: %d", ret);
			return ret;
		}
		len += ret;
	}

	/* End with a frame delimiter. */
	if (len >= SERIAL_BUF_SIZE) {
		LOG_ERR("Buffer overflow: %d", len);
		return -1;
	}
	ctx->uart_tx_buf[len++] = FRAME_DELIMITER;

	/* Send the response buffer. */
	ctx->uart_tx_buf_pos = 0;
	ctx->uart_tx_buf_len = len;
	uart_irq_tx_enable(ctx->uart_dev);

	return 0;
}

static void
qsoc_flash_bridge_rx_process_from_work(struct k_work *rx_process_work)
{
	struct qsoc_flash_bridge_ctx *ctx = CONTAINER_OF(
	    rx_process_work, struct qsoc_flash_bridge_ctx, rx_process_work);
	uint8_t cmd, status, response;
	uint16_t cmd_len;
	int ret;

	/* Unescape the received frame. */
	ret = uart_unescape(ctx->uart_rx_buf, ctx->uart_rx_buf_len);
	if (ret < 0) {
		LOG_ERR("Error unescaping frame: %d", ret);
		return;
	}
	cmd = ctx->uart_rx_buf[0];
	cmd_len = ctx->uart_rx_buf[1] | ctx->uart_rx_buf[2] << 8;

	/* Process the received frame and send the response. */
	switch (cmd) {
	case CMD_NOP:
		ret = uart_send_resp(ctx, cmd, 0, NULL, 0);
		if (ret < 0) {
			LOG_ERR("Error sending response: %d", ret);
			return;
		}
		break;
	case CMD_EXIT_FLASH_MODE:
		ret = uart_send_resp(ctx, cmd, 0, NULL, 0);
		if (ret < 0) {
			LOG_ERR("Error sending response: %d", ret);
		}
		/*
		 * Add a delay to ensure the response is not mangled with the
		 * shell prompt sent after the QSoC-Flash bridge exits.
		 */
		k_msleep(10);
		qsoc_flash_bridge_exit(ctx);
		break;
	case CMD_TRANSFER: {
		const struct spi_buf tx = {.buf = ctx->uart_rx_buf + 3,
					   .len = cmd_len};
		const struct spi_buf_set tx_set = {.buffers = &tx, .count = 1};

		/*
		 * Put the data read from the QM35 device at the end of the
		 * uart_tx_buf.
		 * It will then be copied at the beginning of the buffer by the
		 * uart_escape() function before being sent over the UART.
		 */
		uint8_t *spi_rx_buf =
		    ctx->uart_tx_buf + SERIAL_BUF_SIZE - cmd_len;

		const struct spi_buf rx = {.buf = spi_rx_buf, .len = cmd_len};
		const struct spi_buf_set rx_set = {.buffers = &rx, .count = 1};

		ret = spi_transceive_dt(&ctx->hsspi_config->bus, &tx_set,
					&rx_set);
		status = ret < 0 ? ret : 0;

		ret = uart_send_resp(ctx, cmd, status, spi_rx_buf, cmd_len);
		if (ret < 0) {
			LOG_ERR("Error sending response: %d", ret);
			return;
		}
		break;
	}
	case CMD_SET_CS:
		hsspi_cs_gpio_set(ctx->hsspi_dev, ctx->uart_rx_buf[3] ? 0 : 1);

		ret = uart_send_resp(ctx, cmd, 0, NULL, 0);
		if (ret < 0) {
			LOG_ERR("Error sending response: %d", ret);
			return;
		}
		break;
	case CMD_RESET:
		hsspi_reset_gpio_set(ctx->hsspi_dev, 1);
		k_msleep(2);
		hsspi_reset_gpio_set(ctx->hsspi_dev, 0);

		ret = uart_send_resp(ctx, cmd, 0, NULL, 0);
		if (ret < 0) {
			LOG_ERR("Error sending response: %d", ret);
			return;
		}
		break;
	case CMD_READ_IRQ:
		ret = gpio_pin_get_dt(&ctx->hsspi_config->ss_irq);

		status = ret < 0 ? ret : 0;
		response = ret ? 1 : 0;
		ret = uart_send_resp(ctx, cmd, status, &response, 1);
		if (ret < 0) {
			LOG_ERR("Error sending response: %d", ret);
			return;
		}
		break;
	default:
		/* Bad frame received, prevent further processing. */
		LOG_ERR("Unknown command: %d", cmd);
		ctx->delimiter_received = false;
	}
}

static void qsoc_flash_bridge_handle_input(struct qsoc_flash_bridge_ctx *ctx,
					   uint8_t input)
{
	if (input == FRAME_DELIMITER) {
		if (!ctx->uart_rx_buf_pos) {
			/* Start of frame. */
			ctx->delimiter_received = true;
			ctx->empty_cmd_count++;
			return;
		}
		/* End of frame, process the received data. */
		ctx->uart_rx_buf_len = ctx->uart_rx_buf_pos;
		k_work_submit(&ctx->rx_process_work);
		/* Reset position for next frame. */
		ctx->uart_rx_buf_pos = 0;
		ctx->empty_cmd_count = 0;
		return;
	}
	if (!ctx->delimiter_received)
		return;
	if (ctx->uart_rx_buf_pos >= SERIAL_BUF_SIZE) {
		LOG_ERR("Buffer overflow: %d", ctx->uart_rx_buf_pos);
		return;
	}
	ctx->uart_rx_buf[ctx->uart_rx_buf_pos++] = input;
}

static bool qsoc_flash_bridge_handle_rx(struct qsoc_flash_bridge_ctx *ctx,
					const struct device *dev)
{
	uint8_t recv[32];
	int recv_len, i;

	recv_len = uart_fifo_read(dev, recv, sizeof(recv));
	for (i = 0; i < recv_len; i++) {
		qsoc_flash_bridge_handle_input(ctx, recv[i]);
		if (ctx->empty_cmd_count >= 5) {
			/* Received 5 empty commands, exit. */
			qsoc_flash_bridge_exit(ctx);
			return false;
		}
	}
	return recv_len == sizeof(recv);
}

static void qsoc_flash_bridge_handle_tx(struct qsoc_flash_bridge_ctx *ctx,
					const struct device *dev)
{
	int ret;
	/* Transmission is ready, send the next bytes if available. */
	if (ctx->uart_tx_buf_pos == ctx->uart_tx_buf_len) {
		uart_irq_tx_disable(dev);
		return;
	}

	ret = uart_fifo_fill(dev, &ctx->uart_tx_buf[ctx->uart_tx_buf_pos],
			     ctx->uart_tx_buf_len - ctx->uart_tx_buf_pos);
	if (ret < 0) {
		LOG_ERR("Error sending data: %d", ret);
		return;
	}
	ctx->uart_tx_buf_pos += ret;
}

static void qsoc_flash_bridge_uart_callback(const struct device *dev,
					    void *user_data)
{
	struct qsoc_flash_bridge_ctx *ctx = user_data;

	if (!uart_irq_update(dev)) {
		LOG_ERR("UART IRQ update failed");
		return;
	}
	if (uart_irq_rx_ready(dev) > 0) {
		while (qsoc_flash_bridge_handle_rx(ctx, dev))
			;
	}
	if (uart_irq_tx_ready(dev) > 0) {
		qsoc_flash_bridge_handle_tx(ctx, dev);
	}
}

static void qsoc_flash_bridge_init_from_work(struct k_work *work)
{
	struct qsoc_flash_bridge_ctx *ctx =
	    CONTAINER_OF(work, struct qsoc_flash_bridge_ctx, bridge_init_work);
	int ret;

	/* Stop the shell and wait for it to be stopped. */
	shell_stop_and_uart_acquire(true);

	LOG_INF("The shell is stopped and the QSoC-Flash bridge is started "
		"on the UART.");
	LOG_INF("The shell will be restarted when CMD_EXIT_FLASH_MODE or "
		"'~~~~~' (5 tildes) are received.");

	/* Resume the QM35 device. */
	ret = hsspi_pm_get_device(ctx->hsspi_dev);
	if (ret < 0)
		LOG_ERR("Failed to resume QM35 device: %d", ret);
	/* But disable interrupts because flashing use polling. */
	ret = hsspi_disable_irq(ctx->hsspi_dev);
	if (ret < 0)
		LOG_ERR("Failed to disable QM35 interrupts: %d", ret);
	/* Also resume SPI controller device for all flashing operation. */
	ret = pm_device_runtime_get(ctx->hsspi_config->bus.bus);
	if (ret < 0)
		LOG_ERR("Failed to resume QM35 SPI controller device: %d", ret);

	/* Initialize the UART device. */
	ret = uart_irq_callback_user_data_set(
	    ctx->uart_dev, qsoc_flash_bridge_uart_callback, ctx);
	if (ret < 0)
		LOG_ERR("Failed to set UART callback: %d", ret);
	uart_irq_rx_enable(ctx->uart_dev);
}

static void qsoc_flash_bridge_exit_from_work(struct k_work *work)
{
	struct qsoc_flash_bridge_ctx *ctx =
	    CONTAINER_OF(work, struct qsoc_flash_bridge_ctx, bridge_exit_work);
	int ret;

	/* Disable the QSOC-Flash bridge UART interrupts. */
	uart_irq_rx_disable(ctx->uart_dev);

	/* Suspend QM35 SPI controller device. */
	ret = pm_device_runtime_put(ctx->hsspi_config->bus.bus);
	if (ret < 0)
		LOG_ERR("Failed to suspend QM35 SPI controller device: %d",
			ret);
	/* Re-enable interrupts because QM35 PM suspend assume it is enabled. */
	ret = hsspi_enable_irq(ctx->hsspi_dev);
	if (ret < 0)
		LOG_ERR("Failed to enable QM35 interrupts: %d", ret);
	/* Finally, suspend the QM35 device. */
	ret = hsspi_pm_put_device(ctx->hsspi_dev);
	if (ret < 0)
		LOG_ERR("Failed to resume QM35 device: %d", ret);

	/* Clean up the QSoC-Flash bridge context. */
	k_free(ctx->uart_rx_buf);
	k_free(ctx->uart_tx_buf);
	k_free(ctx);

	/* Restart the shell. */
	shell_start_and_uart_release(false);
}

int qsoc_flash_bridge_cmd(const struct shell *shell, size_t argc, char **argv)
{
	struct qsoc_flash_bridge_ctx *ctx;
	int ret;

	/* Set up the QSoC-Flash bridge context. */
	ctx = k_calloc(1, sizeof(struct qsoc_flash_bridge_ctx));
	if (!ctx) {
		LOG_ERR("Failed to allocate memory for context");
		return -ENOMEM;
	}

	ctx->uart_rx_buf = k_malloc(SERIAL_BUF_SIZE);
	ctx->uart_tx_buf = k_malloc(SERIAL_BUF_SIZE);
	if (!ctx->uart_rx_buf || !ctx->uart_tx_buf) {
		LOG_ERR("Failed to allocate memory for buffers");
		ret = -ENOMEM;
		goto error;
	}

	k_work_init(&ctx->bridge_init_work, qsoc_flash_bridge_init_from_work);
	k_work_init(&ctx->bridge_exit_work, qsoc_flash_bridge_exit_from_work);
	k_work_init(&ctx->rx_process_work,
		    qsoc_flash_bridge_rx_process_from_work);
	ctx->uart_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_shell_uart));
	ctx->hsspi_dev = DEVICE_DT_GET(DT_NODELABEL(qm35));
	ctx->hsspi_config = ctx->hsspi_dev->config;
	ctx->shell = shell;

	/* Start the QSoC-Flash bridge. */
	k_work_submit(&ctx->bridge_init_work);
	return 0;

error:
	k_free(ctx->uart_rx_buf);
	k_free(ctx->uart_tx_buf);
	k_free(ctx);
	return ret;
}

static void qsoc_flash_bridge_exit(struct qsoc_flash_bridge_ctx *ctx)
{
	int ret;

	ret = k_work_submit(&ctx->bridge_exit_work);
	if (ret < 0) {
		LOG_ERR("Failed to submit qsoc_flash_bridge exit work: %d",
			ret);
	}
}
