/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#ifdef CONFIG_Q_ALIRO_UWB_ADAPTER
#include <aliro_access_manager_app.h>
#include <aliro_access_manager_app_params.h>
#endif
#ifdef CONFIG_Q_ALIRO_EXAMPLES_IMPL_ZEPHYR
#include <aliro_app.h>
#include <aliro_app_params.h>
#endif
#include <app_version.h>
#include <360_2d_aoa_app.h>
#include <360_2d_aoa_app_params.h>
#include <device_app.h>
#include <device_app_params.h>
#include <disambiguation_demo.h>
#include <disambiguation_demo_params.h>
#include <dl_tdoa_app.h>
#include <dl_tdoa_app_params.h>
#include <get_calib_app.h>
#include <get_calib_app_params.h>
#include <multi_session_app.h>
#include <multi_session_app_params.h>
#ifdef CONFIG_Q_RTLS_EXAMPLES_IMPL_ZEPHYR
#include <rtls_satellite_app.h>
#include <rtls_satellite_app_params.h>
#include <rtls_dltdoa_app.h>
#include <rtls_dltdoa_app_params.h>
#endif
#include <radar_app.h>
#include <radar_app_params.h>
#include <stdlib.h>
#include <string.h>
#include <twr_app.h>
#include <twr_app_params.h>
#include <uci_bridge.h>
#include <uci_bridge_app.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/shell/shell.h>
#include <zephyr/shell/shell_uart.h>

#include "drivers/uwb/shell.h"
#include "shell_cmd_hyphen.h"
#include "shell_utils.h"
#include "user_button.h"

#include "SEGGER_RTT.h" /* To output qtrace and coredump on JLink RTT. */

LOG_MODULE_REGISTER(main, CONFIG_APP_LOG_LEVEL);

#define UCI_BRIDGE_CMD "uci-bridge"
#define TWR_CMD "cherry-twr-app -C -n 0"

#ifdef CONFIG_USBD_ENABLE
#define USBD_CFG_CMD "usbd_cfg"
int main_usbd_cfg(int argc, char *argv[]);
#endif

int qsoc_flash_bridge_cmd(const struct shell *shell, size_t argc, char **argv);
int main_qtrace(int argc, char *argv[]);
int uwb_coredump_cmd(const struct shell *shell, size_t argc, char **argv);
int uwb_coredump_force_cmd(const struct shell *shell, int argc, char *argv[]);
#ifdef CONFIG_QM_FIRMWARE_EMBEDDED
int main_fwupdate(int argc, char *argv[]);
#define FWUPDATE_USAGE_HELP                                             \
	"Update the QM35 firmware\n"                                    \
	"\nUsage: firmware-update [-c chunk_size]\n"                    \
	"\nOptions:\n"                                                  \
	"\t-c Use the chunk-based API to update the firmware with the " \
	"specified chunk size in bytes.\n"
#endif

#define QTRACE_USAGE_HELP                                                      \
	"\nUsage: qtrace [-s] [-e]\n"                                          \
	"\nOptions:\n"                                                         \
	"\t-s Start qtrace read and forward to the host PC (via JLink RTT).\n" \
	"\t-e End qtrace read and forward to the host PC.\n"

#define COREDUMP_USAGE_HELP                                             \
	"\nUsage: coredump [-s|-e] [-p] [force|reset]\n"                \
	"\nOptions:\n"                                                  \
	"\t-p Only purge coredump without sending it to the host PC.\n" \
	"\t-s Start coredump listener.\n"                               \
	"\t-e Stop coredump listener.\n"                                \
	"\nCommands:\n"                                                 \
	"\tforce Force QM to send a coredump.\n"                        \
	"\treset Force QM to reset.\n"

#ifdef CONFIG_Q_ALIRO_UWB_ADAPTER
static int uwb_aliro_access_manager_cmd(const struct shell *shell, size_t argc,
					char **argv)
{
	return main_aliro_access_manager_app(argc, argv);
}
#endif

#ifdef CONFIG_Q_ALIRO_EXAMPLES_IMPL_ZEPHYR
static int uwb_aliro_cmd(const struct shell *shell, size_t argc, char **argv)
{
	return main_aliro_app(argc, argv);
}
#endif

#ifdef CONFIG_USBD_ENABLE
static int uwb_usbd_cfg_cmd(const struct shell *shell, size_t argc, char **argv)
{
	return main_usbd_cfg(argc, argv);
}
#endif
static int uwb_360_2d_aoa_cmd(const struct shell *shell, size_t argc,
			      char **argv)
{
	return main_360_2d_aoa_app(argc, argv);
}

static int uwb_get_calib_cmd(const struct shell *shell, size_t argc,
			     char **argv)
{
	return main_get_calib_app(argc, argv);
}

static int uwb_multi_session_cmd(const struct shell *shell, size_t argc,
				 char **argv)
{
	return main_multi_session_app(argc, argv);
}

static int uwb_radar_cmd(const struct shell *shell, size_t argc, char **argv)
{
	return main_radar_app(argc, argv);
}

#ifdef CONFIG_Q_RTLS_EXAMPLES_IMPL_ZEPHYR
static int uwb_rtls_dltdoa_cmd(const struct shell *shell, size_t argc,
			       char **argv)
{
	return main_rtls_dltdoa_app(argc, argv);
}

static int uwb_rtls_satellite_cmd(const struct shell *shell, size_t argc,
				  char **argv)
{
	return main_rtls_satellite_app(argc, argv);
}
#endif

static int disambiguation_demo_cmd(const struct shell *shell, size_t argc,
				   char **argv)
{
	return main_disambiguation_demo(argc, argv);
}

static int uwb_dl_tdoa_cmd(const struct shell *shell, size_t argc, char **argv)
{
	return main_dl_tdoa_app(argc, argv);
}

static int uwb_twr_cmd(const struct shell *shell, size_t argc, char **argv)
{
	return main_twr_app(argc, argv);
}

static int uwb_device_cmd(const struct shell *shell, size_t argc, char **argv)
{
	return main_device_app(argc, argv);
}

static int uwb_qtrace_cmd(const struct shell *shell, size_t argc, char **argv)
{
	return main_qtrace(argc, argv);
}

#ifdef CONFIG_QM_FIRMWARE_EMBEDDED
static int uwb_firmware_update_cmd(const struct shell *shell, size_t argc,
				   char **argv)
{
	return main_fwupdate(argc, argv);
}
#endif

enum mainapp_state {
	MAINAPP_STATE_UCI,
	MAINAPP_STATE_SHELL,
	MAINAPP_STATE_TWR,
};
static enum mainapp_state mainapp_state;

static int direct_start_app(int (*func)(int argc, char **argv),
			    const char *orig_cmd)
{
	char *cmd;
	char *argv[8];
	char *space, *next;
	int ret, len, argc = 0;

	len = strlen(orig_cmd);
	cmd = malloc(len + 1);
	if (!cmd) {
		LOG_ERR("Failed to allocate space for command '%s'!", orig_cmd);
		return -1;
	}
	strcpy(cmd, orig_cmd);

	next = cmd;
	while ((space = strchr(next, ' ')) != NULL) {
		argv[argc++] = next;
		*space = '\0';
		next = space + 1;
	}
	argv[argc++] = next;
	argv[argc] = NULL;

	LOG_INF("Starting '%s'", orig_cmd);
	ret = func(argc, argv);
	free(cmd);
	return ret;
}

int main(void)
{
	const struct shell *shell = shell_backend_uart_get_ptr();

	vcom_segger_jlink_workaround();

	SHELL_CMD_REGISTER(cherry_device_app, "cherry-device-app", NULL,
			   DEVICE_APP_USAGE_HELP, uwb_device_cmd);
	SHELL_CMD_REGISTER(cherry_twr_app, "cherry-twr-app", NULL,
			   TWR_APP_USAGE_HELP, uwb_twr_cmd);
	SHELL_CMD_REGISTER(cherry_dl_tdoa_app, "cherry-dl-tdoa-app", NULL,
			   DL_TDOA_APP_USAGE_HELP, uwb_dl_tdoa_cmd);
#ifdef CONFIG_Q_RTLS_EXAMPLES_IMPL_ZEPHYR
	SHELL_CMD_REGISTER(cherry_rtls_satellite_app,
			   "cherry-rtls-satellite-app", NULL,
			   RTLS_SATELLITE_APP_USAGE_HELP,
			   uwb_rtls_satellite_cmd);
	SHELL_CMD_REGISTER(cherry_rtls_dltdoa_app, "cherry-rtls-dltdoa-app",
			   NULL, RTLS_DLTDOA_APP_USAGE_HELP,
			   uwb_rtls_dltdoa_cmd);
#endif
	SHELL_CMD_REGISTER(cherry_radar_app, "cherry-radar-app", NULL,
			   RADAR_APP_USAGE_HELP, uwb_radar_cmd);
	SHELL_CMD_REGISTER(cherry_multi_session_app, "cherry-multi-session-app",
			   NULL, MULTI_SESSION_APP_USAGE_HELP,
			   uwb_multi_session_cmd);
	SHELL_CMD_REGISTER(cherry_get_calib_app, "cherry-get-calib-app", NULL,
			   GET_CALIB_APP_USAGE_HELP, uwb_get_calib_cmd);
	SHELL_CMD_REGISTER(cherry_360_2d_aoa_app, "cherry-360-2d-aoa-app", NULL,
			   AOA_360_2D_APP_USAGE_HELP, uwb_360_2d_aoa_cmd);
#ifdef CONFIG_Q_ALIRO_EXAMPLES_IMPL_ZEPHYR
	SHELL_CMD_REGISTER(cherry_aliro_app, "cherry-aliro-app", NULL,
			   ALIRO_APP_USAGE_HELP, uwb_aliro_cmd);
#endif
#ifdef CONFIG_Q_ALIRO_UWB_ADAPTER
	SHELL_CMD_REGISTER(aliro_access_manager_app, "aliro-access-manager-app",
			   NULL, ALIRO_ACCESS_MANAGER_APP_USAGE_HELP,
			   uwb_aliro_access_manager_cmd);
#endif
#ifdef CONFIG_USBD_ENABLE
	SHELL_CMD_REGISTER(usbd_cfg, "usbd_cfg", NULL,
			   "Configure and initialize the USB descriptor",
			   uwb_usbd_cfg_cmd);
#endif
	SHELL_CMD_REGISTER(hsspi_tests, "hsspi-tests", NULL,
			   "Run some HSSPI driver tests", uwb_hsspi_tests_cmd);
	SHELL_CMD_REGISTER(qtrace, "qtrace", NULL, QTRACE_USAGE_HELP,
			   uwb_qtrace_cmd);
	SHELL_CMD_REGISTER(qsoc_flash_bridge, "qsoc-flash-bridge", NULL,
			   "QSoC-Flash bridge", qsoc_flash_bridge_cmd);
	SHELL_CMD_REGISTER(uci_bridge, "uci-bridge", NULL,
			   UCI_BRIDGE_APP_USAGE_HELP, uwb_uci_bridge_cmd);
	SHELL_CMD_REGISTER(coredump, "coredump", NULL, COREDUMP_USAGE_HELP,
			   uwb_coredump_cmd);
	SHELL_CMD_REGISTER(disambiguration_demo, "door-lock-app", NULL,
			   DOORLOCK_APP_USAGE_HELP, disambiguation_demo_cmd);

#ifdef CONFIG_QM_FIRMWARE_EMBEDDED
	SHELL_CMD_REGISTER(firmware_update, "firmware-update", NULL,
			   FWUPDATE_USAGE_HELP, uwb_firmware_update_cmd);
#endif

	LOG_INF("Zephyr UWB Example Application %s",
		STRINGIFY(APP_BUILD_VERSION));

#if CONFIG_USBD_ENABLE
	direct_start_app(main_usbd_cfg, USBD_CFG_CMD);
#endif

#if CONFIG_UCI_BRIDGE_START_AT_BOOT
	LOG_INF("Auto-starting UCI bridge, switching UART speed to 115200.");
	k_msleep(10);
	mainapp_state = MAINAPP_STATE_UCI;
	/* Wait until shell is ready.
	 * Else, shell_uninit() don't work as expected. */
	while (!shell_ready(shell))
		k_msleep(1);
	shell_stop_and_uart_acquire(true);
#else
	mainapp_state = MAINAPP_STATE_SHELL;
	/* Wait until shell is ready to avoid error in switch below. */
	while (!shell_ready(shell))
		k_msleep(1);
#endif

	/* Main loop: Bridge or shell or twr. */
	while (1) {
		switch (mainapp_state) {
		case MAINAPP_STATE_UCI:
			/* Start the UCI bridge. */
			direct_start_app(main_uci_bridge_app, UCI_BRIDGE_CMD);
			/* UCI bridge exit because of button or received 4 0xff chars */
			if (mainapp_state == MAINAPP_STATE_UCI)
				mainapp_state = MAINAPP_STATE_SHELL;
			break;
		case MAINAPP_STATE_SHELL:
			/* Reconfigure the shell uart and restart the shell. */
			if (!shell_ready(shell)) {
				shell_uart_configure(
				    DT_PROP_OR(DT_CHOSEN(zephyr_shell_uart),
					       current_speed, 0),
				    DT_PROP(DT_CHOSEN(zephyr_shell_uart),
					    hw_flow_control));
				shell_start_and_uart_release(true);
			}
			/* Wait until shell is stopped by button. */
			while (mainapp_state == MAINAPP_STATE_SHELL)
				k_msleep(1);
			while (shell_ready(shell))
				k_msleep(1);
			break;
		case MAINAPP_STATE_TWR:
			/* Reconfigure the shell uart. */
			shell_uart_configure(
			    DT_PROP_OR(DT_CHOSEN(zephyr_shell_uart),
				       current_speed, 0),
			    DT_PROP(DT_CHOSEN(zephyr_shell_uart),
				    hw_flow_control));

			/* Start the TWR. */
			direct_start_app(main_twr_app, TWR_CMD);
			break;
		}
	}
	return 0;
}
