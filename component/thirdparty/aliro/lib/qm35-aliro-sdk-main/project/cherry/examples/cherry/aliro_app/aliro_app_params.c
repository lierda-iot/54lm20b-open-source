/*
 * This file contains parameters' parsing for aliro_app sample.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "aliro_app_params.h"

#include <unistd.h>
#include <util_convert.h>
#include <util_log.h>
#ifdef CONFIG_CHERRY_EXAMPLES_ZEPHYR
#include <getopt.h>
#endif

#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT
static void aliro_app_usage(void)
{
	QLOGD("%s", ALIRO_APP_USAGE_HELP);
}
#endif

bool get_runtime_aliro_app_param(int argc, char *argv[],
				 struct app_aliro_parameter *params)
{
#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT
	int opt;
	char *endptr;
	unsigned long int value;
	uint32_t key_value;
#ifdef CONFIG_CHERRY_EXAMPLES_ZEPHYR
	/* On zephyr, getopt must be reseted between multiple calls. */
	getopt_init();
#endif
	while ((opt = getopt(argc, argv, OPTSTR)) != -1)
		switch (opt) {
		case 'C':
			params->is_controller = false;
			break;
		case 'n':
			if (!util_convert_arg_to_uint16(
				    optarg, &params->max_nb_measurements)) {
				QLOGE("Invalid number of measurements.");
				return false;
			}
			break;
		case 'N':
			if (!util_convert_arg_to_uint8(optarg,
						       &params->nb_controlee)) {
				QLOGE("Invalid number of controlees.");
				return false;
			}
			break;
		case 'i':
			if (!util_convert_arg_to_uint32(
				    optarg, &params->config->session_id)) {
				QLOGE("Invalid session ID.");
				return false;
			}
			break;
		case 'u':
			if (!util_convert_arg_to_uint16(
				    optarg, &params->config->uwb_config_id)) {
				QLOGE("Invalid UWB configuration identifier.");
				return false;
			}
			break;
		case 'P':
			if (!util_convert_arg_to_uint8(
				    optarg,
				    &params->config->pulse_shape_combo)) {
				QLOGE("Invalid pulse shape combo.");
				return false;
			}
			break;
		case 'c':
			if (!util_convert_arg_to_uint8(
				    optarg, &params->config->channel)) {
				QLOGE("Invalid channel number.");
				return false;
			}
			break;
		case 'S':
			if (!util_convert_arg_to_uint8(
				    optarg, &params->config->sync_code_index)) {
				QLOGE("Invalid sync code index.");
				return false;
			}
			break;
		case 'R':
			if (!util_convert_arg_to_uint32(
				    optarg,
				    &params->config->ranging_duration_ms)) {
				QLOGE("Invalid ranging duration in ms.");
				return false;
			}
			break;
		case 'x':
			if (!util_convert_arg_to_uint8(
				    optarg, &params->config->slot_per_rr)) {
				QLOGE("Invalid number of slots per ranging round.");
				return false;
			}
			break;
		case 'e':
			if (!util_convert_arg_to_uint16(
				    optarg, &params->config->slot_duration)) {
				QLOGE("Invalid slot duration in RSTU.");
				return false;
			}
			break;
		case 'H':
			value = strtoul(optarg, &endptr, 0);

			if (*endptr != '\0' ||
			    value > CHERRY_CCC_HOPPING_MODE_DISABLE) {
				QLOGE("Invalid hopping mode.");
				return false;
			}
			params->config->hopping_mode =
				(enum cherry_ccc_hopping_mode)value;
			break;
		case 'K':
			if (!util_convert_arg_to_uint32(optarg, &key_value)) {
				QLOGE("Invalid hopping mode key. Format: 0x01234567");
				return false;
			}

			/* Store in reverse byte order {0x67, 0x45, 0x23, 0x01} */
			params->config->hop_mode_key[0] =
				(uint8_t)(key_value & 0xFF);
			params->config->hop_mode_key[1] =
				(uint8_t)((key_value >> 8) & 0xFF);
			params->config->hop_mode_key[2] =
				(uint8_t)((key_value >> 16) & 0xFF);
			params->config->hop_mode_key[3] =
				(uint8_t)((key_value >> 24) & 0xFF);
			break;
		case 't':
			if (!util_convert_arg_to_uint32(
				    optarg, &params->config->sts_index)) {
				QLOGE("Invalid STS index.");
				return false;
			}
			break;
		case 'M':
			if (!util_convert_arg_to_uint8(
				    optarg, &params->config->mac_mode)) {
				QLOGE("Invalid MAC mode.");
				return false;
			}
			break;
		case 'T':
			if (!util_convert_arg_to_uint64(
				    optarg, &params->config->uwb_time_us)) {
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
		case 'Y':
			params->country_code = optarg;
			break;
		case 'Z':
			params->config_path = optarg;
			break;
#endif
		case 'h':
		default:
			aliro_app_usage();
			return false;
		}
	if (params->is_controller &&
	    (params->r2_antennas[0] != 0 || params->r2_antennas[1] != 0)) {
		QLOGE("Antenna set for 2nd round is only available for Responder.");
	}
	if (params->config->mac_mode <= 0x40 &&
	    (params->r2_antennas[0] != 0 || params->r2_antennas[1] != 0)) {
		QLOGE("Antenna set for 2nd round is only available in Aliro MAC mode 1");
		return false;
	}
#endif
	return true;
}
