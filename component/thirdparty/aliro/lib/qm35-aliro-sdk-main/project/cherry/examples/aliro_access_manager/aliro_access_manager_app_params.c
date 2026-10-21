/*
 * This file contains parameters' parsing for aliro access manager app sample.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "aliro_access_manager_app_params.h"

#include <qlog.h>
#include <unistd.h>
#include <util_convert.h>
#ifdef CONFIG_CHERRY_EXAMPLES_ZEPHYR
#include <getopt.h>
#endif

#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT
#ifdef CONFIG_CHERRY_CALIB_FOLDER
#define OPTSTR "hi:u:P:c:S:R:e:H:K:t:M:T:A:B:l:d:Y:Z:"
#else
#define OPTSTR "hi:u:P:c:S:R:e:H:K:t:M:T:A:B:l:d:"
#endif
#endif

#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT

#define LOG_INVALID_HOPPING()                                                 \
	do {                                                                  \
		QLOGE("Invalid hopping config %s, allowed values are:", str); \
		QLOGE(" - 0x%02X (Disabled)", ALIRO_HOPPING_CONFIG_DISABLED); \
		QLOGE(" - 0x%02X (Continuous default)",                       \
		      ALIRO_HOPPING_CONFIG_CONTINUOUS_DEFAULT);               \
		QLOGE(" - 0x%02X (Adaptive default)",                         \
		      ALIRO_HOPPING_CONFIG_ADAPTIVE_DEFAULT);                 \
	} while (0)

static inline bool convert_arg_to_hopping_config(const char *str,
						 enum aliro_hopping_config *out)
{
	uint8_t value;
	if (!util_convert_arg_to_uint8(str, &value)) {
		LOG_INVALID_HOPPING();
		return false;
	}

	switch (value) {
	case ALIRO_HOPPING_CONFIG_DISABLED:
	case ALIRO_HOPPING_CONFIG_CONTINUOUS_DEFAULT:
	case ALIRO_HOPPING_CONFIG_ADAPTIVE_DEFAULT:
		*out = (enum aliro_hopping_config)value;
		return true;
	}
	LOG_INVALID_HOPPING();
	return false;
}

#undef LOG_INVALID_HOPPING

static void aliro_access_manager_app_usage(void)
{
	QLOGD("%s", ALIRO_ACCESS_MANAGER_APP_USAGE_HELP);
}
#endif

bool get_runtime_aliro_access_manager_app_param(
	int argc, char *argv[],
	struct app_aliro_access_manager_parameter *params)
{
#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT
	int opt;
	uint32_t key_value;
#ifdef CONFIG_CHERRY_EXAMPLES_ZEPHYR
	/* On zephyr, getopt must be reseted between multiple calls. */
	getopt_init();
#endif
	while ((opt = getopt(argc, argv, OPTSTR)) != EOF)
		switch (opt) {
		case 'i':
			if (!util_convert_arg_to_uint32(optarg,
							&params->session_id)) {
				QLOGE("Invalid session ID.");
				return false;
			}
			break;
		case 'u':
			if (!util_convert_arg_to_uint16(
				    optarg, &params->uwb_config_id)) {
				QLOGE("Invalid UWB configuration identifier.");
				return false;
			}
			break;
		case 'P':
			if (!util_convert_arg_to_uint8(
				    optarg, &params->pulse_shape_combo)) {
				QLOGE("Invalid pulse shape combo.");
				return false;
			}
			break;
		case 'c':
			if (!util_convert_arg_to_uint8(optarg,
						       &params->channel)) {
				QLOGE("Invalid channel number.");
				return false;
			}
			break;
		case 'S':
			if (!util_convert_arg_to_uint8(
				    optarg, &params->sync_code_index)) {
				QLOGE("Invalid sync code index.");
				return false;
			}
			break;
		case 'R':
			if (!util_convert_arg_to_uint8(
				    optarg, &params->minimum_ran_multiplier)) {
				QLOGE("Invalid min ran multiplier.");
				return false;
			}
			break;
		case 'e':
			if (!util_convert_arg_to_uint8(
				    optarg, &params->number_chaps_per_slot)) {
				QLOGE("Invalid number of chaps per slot.");
				return false;
			}
			break;
		case 'H':
			if (!convert_arg_to_hopping_config(
				    optarg, &params->hopping_config)) {
				return false;
			}
			break;
		case 'K':
			if (!util_convert_arg_to_uint32(optarg, &key_value)) {
				QLOGE("Invalid hopping mode key. Format: 0x01234567");
				return false;
			}

			/* Store in reverse byte order {0x67, 0x45, 0x23, 0x01} */
			params->hop_mode_key[0] = (uint8_t)(key_value & 0xFF);
			params->hop_mode_key[1] =
				(uint8_t)((key_value >> 8) & 0xFF);
			params->hop_mode_key[2] =
				(uint8_t)((key_value >> 16) & 0xFF);
			params->hop_mode_key[3] =
				(uint8_t)((key_value >> 24) & 0xFF);
			break;
		case 't':
			if (!util_convert_arg_to_uint32(optarg,
							&params->sts_index)) {
				QLOGE("Invalid STS index.");
				return false;
			}
			break;
		case 'M':
			if (!util_convert_arg_to_uint8(optarg,
						       &params->mac_mode)) {
				QLOGE("Invalid MAC mode.");
				return false;
			}
			break;
		case 'T':
			if (!util_convert_arg_to_uint64(optarg,
							&params->uwb_time_us)) {
				QLOGE("Invalid UWB time in microseconds.");
				return false;
			}
			break;
		case 'A': {
			int ant1, ant2;

			if (sscanf(optarg, "%d:%d", &ant1, &ant2) != 2) {
				QLOGE("Invalid antenna format. Use '-A ant1:ant2'");
				return false;
			}
			if (ant1 < 0 || ant1 > 7 || ant2 < 0 || ant2 > 7) {
				QLOGE("Antenna values must be between 0 and 7");
				return false;
			}
			params->r1_antennas[0] = (uint8_t)ant1;
			params->r1_antennas[1] = (uint8_t)ant2;
			break;
		}
		case 'B': {
			int ant1, ant2;
			if (sscanf(optarg, "%d:%d", &ant1, &ant2) != 2) {
				QLOGE("Invalid antenna format. Use '-B ant1:ant2'");
				return false;
			}
			if (ant1 < 0 || ant1 > 7 || ant2 < 0 || ant2 > 7) {
				QLOGE("Antenna values must be between 0 and 7");
				return false;
			}
			params->r2_antennas[0] = (uint8_t)ant1;
			params->r2_antennas[1] = (uint8_t)ant2;
			break;
		}
		case 'l':
			if (!util_convert_arg_to_log_level(
				    optarg, &params->log_level)) {
				QLOGE("Invalid log level.");
				return false;
			}
			break;
		case 'd':
			params->device = optarg;
			break;
#ifdef CONFIG_CHERRY_CALIB_FOLDER
		case 'Y': {
			params->country_code = optarg;
			break;
		}
		case 'Z': {
			params->config_path = optarg;
			break;
		}
#endif

		case 'h':
		default:
			aliro_access_manager_app_usage();
			return false;
		}
	if (params->mac_mode <= 0x40 &&
	    (params->r2_antennas[0] != 0 || params->r2_antennas[1] != 0)) {
		QLOGE("Antenna set for 2nd round is only available in Aliro MAC mode 1");
		return false;
	}
#endif
	return true;
}
