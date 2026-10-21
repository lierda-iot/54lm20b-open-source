/*
 * This file contains parameters' structure and define for 360_2d_aoa_app sample.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <cherry/cherry_fira.h>
#include <stdbool.h>
#include <stdint.h>
#include <util_common_param.h>

#define AOA_360_2D_APP_NAME "cherry-360-2d-aoa-app"

#ifndef CONFIG_CHERRY_CALIB_FOLDER
#define CALIB_APP_USAGE_HELP_COMMAND_EXT ""
#define CALIB_APP_USAGE_HELP_EXT ""
#else
#define CALIB_APP_USAGE_HELP_COMMAND_EXT \
	" [-Y country_code] [-Z configuration_path]"
#define CALIB_APP_USAGE_HELP_EXT                                                           \
	"\t-Y CODE\t\tSelect the country code. Configuration path needds to be set too\n " \
	"\t-Z PATH\t\tSelect the path of the config folder\n "
#endif

#ifdef CONFIG_CHERRY_EXAMPLES_ZEPHYR
#define NPZ_APP_USAGE_HELP_COMMAND_EXT ""
#define NPZ_APP_USAGE_HELP_EXT ""
#else
#define NPZ_APP_USAGE_HELP_COMMAND_EXT " [-N file] [-M name]"
#define NPZ_APP_USAGE_HELP_EXT                                                                \
	"\t-N file\tspecify NPZ file path containing the LUT data\n"                          \
	"\t-M name\tspecify the array name in the NPZ file to use for LUT (default: 'lut')\n" \
	"\t\t\tNote: When both -N and -M are specified, debug mode is activated and the full LUT structure will be printed\n "
#endif

#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT
#define AOA_360_2D_APP_USAGE_HELP                                                                                                              \
	"\nUsage: " AOA_360_2D_APP_NAME                                                                                                        \
	" [-C] [-A N] [-h] [-n N] [-i N] [-p N] [-P N] [-R] [-m N] [-e N] [-v N] [-c [5|9]] [-l N] [-d device]" NPZ_APP_USAGE_HELP_COMMAND_EXT \
		CALIB_APP_USAGE_HELP_COMMAND_EXT "\n"                                                                                          \
	"\nOptions:\n"                                                                                                                         \
	"\t-C\t\tact as controlee (default act as controller)\n"                                                                               \
	"\t-A N\t\tset address of the device [Controlee Only]\n"                                                                               \
	"\t-h\t\tshow this help message\n"                                                                                                     \
	"\t-n N\t\tset the number of measurements (default 50)\n"                                                                              \
	"\t-i N\t\tset the interval duration in ms (default 200ms)\n"                                                                          \
	"\t-p N\t\tset the preamble code index\n"                                                                                              \
	"\t-P N\t\tset the PHY parameter set (should be between 1 and MAX_PRF_SET_ID)\n"                                                       \
	"\t-R\t\tenable RSSI reporting\n"                                                                                                      \
	"\t-m N\t\tset the max rr retry value (default 0)\n"                                                                                   \
	"\t-e N\t\tset the report config setting (default 0x07)\n"                                                                             \
	"\t\t\tb0 = TOF report (0: Disable, 1: Enable)\n"                                                                                      \
	"\t\t\tb1 = AOA Azimuth report (0: Disable, 1: Enable)\n"                                                                              \
	"\t\t\tb2 = AOA elevation report (0: Disable, 1: Enable)\n"                                                                            \
	"\t\t\tb3 = AOA FOM report (0: Disable, 1: Enable)\n"                                                                                  \
	"\t-v N\t\tset the STS configuration\n"                                                                                                \
	"\t-c [5|9]\tset the UWB channel to use (default 9)\n"                                                                                 \
	"\t-l N\t\tset cherry's log level (default is 2 for warning)\n"                                                                        \
	"\t-d device\tselect the UWB device to use\n" NPZ_APP_USAGE_HELP_EXT                                                                   \
		CALIB_APP_USAGE_HELP_EXT "\tCommand lines :\n"                                                                                 \
	"\tController :\tcherry-360-2d-aoa-app\n"                                                                                              \
	"\tControlee :\tcherry-360-2d-aoa-app -C\n"
#else
#define AOA_360_2D_APP_USAGE_HELP ""
#endif

/*
 * Parameters for the 360 2D AoA app - using the same structure as twr_app
 */
struct app_360_2d_aoa_parameter {
	uint16_t short_addr;
	uint32_t session_id;
	bool is_controller;
	uint16_t max_nb_measurements;
	int interval_ms;
	uint8_t preamble_code_index;
	uint8_t report_rssi;
	uint8_t ant_set_id;
	uint16_t max_rr_retry;
	uint8_t result_report_config;
	uint8_t sts_config;
	int channel;
	const struct cherry_fira_phy_params *phy_params;
	const char *device;
	enum cherry_log_level log_level;
#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
	const char *npz_file_path; /* Path to NPZ file containing LUT data */
	const char
		*npz_array_name; /* Array name within NPZ file to use for LUT */
#endif
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	const char *config_path;
	const char *country_code;
#endif
};

/* Get runtime parameters */
bool get_runtime_360_2d_aoa_app_param(int argc, char *argv[],
				      struct app_360_2d_aoa_parameter *params);
