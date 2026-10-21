/*
 * This file contains parameters' structure and define for aliro access manager sample.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <aliro_uwb_adapter/aliro_uwb_adapter.h>
#include <cherry/cherry.h>
#include <stdbool.h>
#include <stdint.h>

#define ALIRO_ACCESS_MANAGER_APP_NAME "aliro-access-manager-app"

#ifndef CONFIG_CHERRY_CALIB_FOLDER
#define CALIB_APP_USAGE_HELP_COMMAND_EXT ""
#define CALIB_APP_USAGE_HELP_EXT ""
#else
#define CALIB_APP_USAGE_HELP_COMMAND_EXT \
	" [-Y country_code] [-Z configuration_path]"
#define CALIB_APP_USAGE_HELP_EXT                                                           \
	"\t-Y CODE\t\tSelect the country code. Configuration path needds to be set too\n " \
	"\t-Z PATH\t\tSelect the path of the config folder\n "
#endif

#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT
#define ALIRO_ACCESS_MANAGER_APP_USAGE_HELP                                                                          \
	"\nUsage: " ALIRO_ACCESS_MANAGER_APP_NAME                                                                    \
	" [-i N] [-u N] [-P N] [-c N] [-S N] [-R N] [-e N] [-H N] [-K N] [-t N] [-M N] [-T N] "                      \
	"[-A [0-7]:[0-7]] [-B [0-7]:[0-7]] [-l N] [-d device]" CALIB_APP_USAGE_HELP_COMMAND_EXT                      \
	"\nOptions:\n"                                                                                               \
	"\nGeneric parameters:\n"                                                                                    \
	"\t-l N\t\tset cherry's log level (default is 2 for warning)\n"                                              \
	"\t-d device\tset the device path (uci or tty) (default is /dev/uci0)\n" CALIB_APP_USAGE_HELP_EXT            \
	"\nParameters for Reader device configuration:\n"                                                            \
	"\t-i N\t\tset session_id (default 1)\n"                                                                     \
	"\t-S N\t\tset sync_code_index (default 10)\n"                                                               \
	"\t-R N\t\tset minimum ran multiplier (default 1), ranging duration = ran multiplier * 96 ms\n"              \
	"\t-e N\t\tset number chaps per slot (6), slot duration = nb chaps * 400 (default 6)\n"                      \
	"\t\t\tAvailable values: 3, 4, 6, 8, 9, 12, 24\n"                                                            \
	"\t-H N\t\tset hopping_config (default 0x00)\n"                                                              \
	"\t\t\t0x00: Disabled\n"                                                                                     \
	"\t\t\t0xA1: Continuous default\n"                                                                           \
	"\t\t\t0xA3: Adaptive default\n"                                                                             \
	"\t-M N\t\tset mac_mode, Bits [b5-b0] SHALL be set if [b7, b6] set to decimal value 1.\n"                    \
	"\t\t\tOtherwise, bits [b5-b0] will be ignored. (default 0x00)\n"                                            \
	"\t-A [0-7]:[0-7]\tset antenna set using the antenna X:Y, with X as Tx antenna and Y as Rx for 1st round.\n" \
	"\t-B [0-7]:[0-7]\tEnable a 2nd ranging round using the antenna X:Y, with X as Tx antenna and Y as Rx\n"     \
	"\t\t\tThis can be used to distinguish between indoor and outdoor devices.\n"                                \
	"\nParameters for User device emulation:\n"                                                                  \
	"\t-u N\t\tset UWB configuration identifier (default 0x0000)\n"                                              \
	"\t-P N\t\tset pulse_shape_combo (default 0x11)\n"                                                           \
	"\t-c N\t\tset channel number (default 5)\n"                                                                 \
	"\t-K N\t\tset hop mode key (format: 0x01234567)\n"                                                          \
	"\t-t N\t\tset sts_index (default 0)\n"                                                                      \
	"\t-T N\t\tset uwb_time_us in microseconds (default 0 = immediate start)\n"                                  \
	"\n"                                                                                                         \
	"\nNote: number of slots per ranging round is fixed to 12\n"                                                 \
	"\nExample command line:\n"                                                                                  \
	"\taliro-access-manager-app -l 4\n"
#endif

#define ALIRO_HOP_MODE_KEY_SIZE 4

struct app_aliro_access_manager_parameter {
	uint32_t session_id;
	uint16_t uwb_config_id;
	uint8_t pulse_shape_combo;
	uint8_t channel;
	uint8_t sync_code_index;
	uint8_t minimum_ran_multiplier;
	uint8_t number_chaps_per_slot;
	enum aliro_hopping_config hopping_config;
	uint8_t hop_mode_key[ALIRO_HOP_MODE_KEY_SIZE];
	uint32_t sts_index;
	uint8_t mac_mode;
	uint64_t uwb_time_us;
	uint8_t r1_antennas[2];
	uint8_t r2_antennas[2];
	const char *device;
	enum cherry_log_level log_level;
	uint8_t calib_nb;
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	const char *config_path;
	const char *country_code;
#endif
};

bool get_runtime_aliro_access_manager_app_param(
	int argc, char *argv[],
	struct app_aliro_access_manager_parameter *params);
