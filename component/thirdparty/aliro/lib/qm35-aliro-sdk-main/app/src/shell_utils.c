/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "shell_utils.h"

#include <zephyr/shell/shell.h>
#include <zephyr/shell/shell_uart.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/reboot.h>

LOG_MODULE_REGISTER(uart_utils, CONFIG_APP_LOG_LEVEL);

/* Arbitrary 64 bits value to detect the warm boot. */
#define MAGIC_WARM_BOOT_FLAG 0xBABACAFECAFEBABAULL

#if !DT_NODE_HAS_COMPAT(DT_CHOSEN(zephyr_shell_uart), zephyr_cdc_acm_uart)
static uint64_t warm_boot_flag __attribute__((section(".noinit")));
#endif

static void shell_init_from_work(struct k_work *work)
{
	const struct shell *shell = shell_backend_uart_get_ptr();
	const struct device *const dev =
	    DEVICE_DT_GET(DT_CHOSEN(zephyr_shell_uart));
	bool log_backend = CONFIG_SHELL_BACKEND_SERIAL_LOG_LEVEL > 0;
	uint32_t level =
	    (CONFIG_SHELL_BACKEND_SERIAL_LOG_LEVEL > LOG_LEVEL_DBG) ?
		CONFIG_LOG_MAX_LEVEL :
		CONFIG_SHELL_BACKEND_SERIAL_LOG_LEVEL;

	int ret =
	    shell_init(shell, dev, shell->ctx->cfg.flags, log_backend, level);
	if (ret != 0) {
		LOG_ERR("Failed to re-init shell %d", ret);
	}
}

static int shell_reinit_trigger(void)
{
	static struct k_work shell_init_work;

	k_work_init(&shell_init_work, shell_init_from_work);
	return k_work_submit(&shell_init_work);
}

static void shell_uninit_cb(const struct shell *sh, int res)
{
}

void shell_stop_and_uart_acquire(bool wait)
{
	const struct shell *shell = shell_backend_uart_get_ptr();
	/* WARNING: This function cannot be called from an uart shell command.
	 * Especially if wait = true. */
	shell_uninit(shell, shell_uninit_cb);
	/* Wait until shell thread quit. */
	while (wait && shell_ready(shell)) {
		k_msleep(1);
	}
}

void shell_start_and_uart_release(bool wait)
{
	const struct shell *shell = shell_backend_uart_get_ptr();
	shell_reinit_trigger();
	/* Wait until shell is ready. */
	while (wait && !shell_ready(shell)) {
		k_msleep(1);
	}
}

int shell_uart_configure(uint32_t baudrate, bool use_rts_cts)
{
#if !DT_NODE_HAS_COMPAT(DT_CHOSEN(zephyr_shell_uart), zephyr_cdc_acm_uart)
	const struct device *uart = DEVICE_DT_GET(DT_CHOSEN(zephyr_shell_uart));
	struct uart_config cur_uart_cfg, uart_cfg;

	uart_config_get(uart, &cur_uart_cfg);
	memcpy(&uart_cfg, &cur_uart_cfg, sizeof(uart_cfg));

	uart_cfg.baudrate = baudrate;
	uart_cfg.data_bits = UART_CFG_DATA_BITS_8;
	uart_cfg.parity = UART_CFG_PARITY_NONE;
	uart_cfg.stop_bits = UART_CFG_STOP_BITS_1;
	uart_cfg.flow_ctrl = use_rts_cts ? UART_CFG_FLOW_CTRL_RTS_CTS :
					   UART_CFG_FLOW_CTRL_NONE;

	if (!memcmp(&uart_cfg, &cur_uart_cfg, sizeof(uart_cfg)))
		return 0;

	return uart_configure(uart, &uart_cfg);
#else
	return 0;
#endif
}

/**
 * @brief SEGGER JLink OB VCOM workaround function.
 *
 * These is an issue with the SEGGER JLink OB VCOM:
 * The serial lines are only configured when the serial port is opened on the
 * host side or on the first written character on the embedded side.
 * So if the serial port was not opened before Zephyr was booted, the UART will
 * not function correctly.
 * This workaround detects the cold boot and send one character on the UART.
 * This will configure the serial lines on the SEGGER JLink OB UAER.
 * Then, it reboots Zephyr. After that, the UART works fine.
 */
void vcom_segger_jlink_workaround(void)
{
#if !DT_NODE_HAS_COMPAT(DT_CHOSEN(zephyr_shell_uart), zephyr_cdc_acm_uart)
	const struct device *uart = DEVICE_DT_GET(DT_CHOSEN(zephyr_shell_uart));

	if (warm_boot_flag != MAGIC_WARM_BOOT_FLAG) {
		warm_boot_flag = MAGIC_WARM_BOOT_FLAG;
		/* Send 01010101b to ease the UART synchronization. */
		uart_poll_out(uart, 0x55);
		sys_reboot(0);
	}
#endif
}
