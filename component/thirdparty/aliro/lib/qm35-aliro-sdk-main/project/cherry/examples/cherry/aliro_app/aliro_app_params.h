/*
 * This file contains parameters' structure and define for aliro_app sample.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <cherry/cherry_ccc.h>
#include <stdbool.h>
#include <stdint.h>
#include <util_common_param.h>

#define ALIRO_APP_NAME "cherry-aliro-app"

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
#ifdef CONFIG_CHERRY_CALIB_FOLDER
#define OPTSTR "Cn:N:i:u:P:c:S:R:x:e:H:K:t:M:T:A:B:hl:d:Y:Z:"
#else
#define OPTSTR "Cn:N:i:u:P:c:S:R:x:e:H:K:t:M:T:A:B:hl:d:"
#endif
#endif

#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT
#define ALIRO_APP_USAGE_HELP                                                                                                                                                                                   \
	"\nUsage: " ALIRO_APP_NAME                                                                                                                                                                             \
	" [-C] [-n N] [-N N] [-i N] [-u N] [-P N] [-c N] [-S N] [-R N] [-x N] [-e N] [-H N] [-K N] [-t N] [-M N] [-T N] [-A [0-7]:[0-7]] [-B [0-7]:[0-7]] [-l N] [-d device]" CALIB_APP_USAGE_HELP_COMMAND_EXT \
	"\n"                                                                                                                                                                                                   \
	"\nOptions:\n"                                                                                                                                                                                         \
	"\t-C\t\tact as controlee (default act as controller)\n"                                                                                                                                               \
	"\t-n N\t\tset number of measurements (default -1).\n"                                                                                                                                                 \
	"\t-N N\t\tset number of controlees (default 1)\n"                                                                                                                                                     \
	"\t-i N\t\tset session_id (default 1)\n"                                                                                                                                                               \
	"\t-u N\t\tset UWB configuration identifier (default 0x0000)\n"                                                                                                                                        \
	"\t-P N\t\tset pulse_shape_combo (default 0x11)\n"                                                                                                                                                     \
	"\t-c N\t\tset channel number (default 5)\n"                                                                                                                                                           \
	"\t-S N\t\tset sync_code_index (default 10)\n"                                                                                                                                                         \
	"\t-R N\t\tset ranging_duration_ms (default 96)\n"                                                                                                                                                     \
	"\t-x N\t\tset slot_per_rr - slots per ranging round (default 12)\n"                                                                                                                                   \
	"\t-e N\t\tset slot_duration in RSTU (default 2400)\n"                                                                                                                                                 \
	"\t-H N\t\tset hopping_mode (0=disabled, default)\n"                                                                                                                                                   \
	"\t-K N\t\tset hop mode key (format: 0x01234567)\n"                                                                                                                                                    \
	"\t-t N\t\tset sts_index (default 0)\n"                                                                                                                                                                \
	"\t-M N\t\tset mac_mode, Bits [b5-b0] SHALL be set if [b7, b6] set to decimal value 1. Otherwise, bits [b5-b0] will be ignored. (default 0x00)\n"                                                      \
	"\t-T N\t\tset uwb_time_us in microseconds (default 0 = immediate start)\n"                                                                                                                            \
	"\t-A [0-7]:[0-7]\tset antenna set using the antenna X:Y, with X as Tx antenna and Y as Rx for 1st round.\n"                                                                                           \
	"\t-B [0-7]:[0-7]\tEnable a 2nd ranging round using the antenna X:Y, with X as Tx antenna and Y as Rx. This can be used to distinguish between indoor and outdoor devices.\n"                          \
	"\t-l N\t\tset cherry's log level (default is 2 for warning)\n"                                                                                                                                        \
	"\t-d device\tset the device path (UCI or TTY) (default is /dev/uci0)\n" CALIB_APP_USAGE_HELP_EXT                                                                                                      \
	"\n"                                                                                                                                                                                                   \
	"\nExample command line:\n"                                                                                                                                                                            \
	"\tController :\tcherry-aliro-app\n"                                                                                                                                                                   \
	"\tControlee :\tcherry-aliro-app -C\n"
#endif

struct app_aliro_parameter {
	struct cherry_ccc_aliro_session_config *config;
	bool is_controller;
	uint8_t nb_controlee;
	uint8_t r1_antennas[2];
	uint8_t r2_antennas[2];
	uint16_t max_nb_measurements;
	const char *device;
	enum cherry_log_level log_level;
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	const char *config_path;
	const char *country_code;
#endif
};

bool get_runtime_aliro_app_param(int argc, char *argv[],
				 struct app_aliro_parameter *params);
