/*
 * This file contains parameters' parsing for 360_2d_aoa_app sample.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "360_2d_aoa_app_params.h"

#include <unistd.h>
#include <util_convert.h>
#include <util_log.h>
#ifdef CONFIG_CHERRY_EXAMPLES_ZEPHYR
#include <getopt.h>
#endif

#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT
#ifdef CONFIG_CHERRY_CALIB_FOLDER
#define OPTSTR_CAL "Y:Z:"
#else
#define OPTSTR_CAL ""
#endif

#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
#define OPTSTR_NPZ "N:M:"
#else
#define OPTSTR_NPZ ""
#endif

#define OPTSTR "CA:Dan:i:p:P:RS:m:e:v:c:hl:d:" OPTSTR_CAL OPTSTR_NPZ
#endif

#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT
static void aoa_360_2d_app_usage(void)
{
	QLOGD("%s", AOA_360_2D_APP_USAGE_HELP);
}
#endif

#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT
static bool value_in_array(uint16_t val, const uint16_t *arr, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		if (arr[i] == val)
			return true;
	}
	return false;
}
#endif

bool get_runtime_360_2d_aoa_app_param(int argc, char *argv[],
				      struct app_360_2d_aoa_parameter *params)
{
#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT
	int opt;
	bool is_hprf = false;

#ifdef CONFIG_CHERRY_EXAMPLES_ZEPHYR
	/* On zephyr, getopt must be reseted between multiple calls. */
	getopt_init();
#endif
	while ((opt = getopt(argc, argv, OPTSTR)) != -1)
		switch (opt) {
		case 'C':
			/* Setup address for first controlee. */
			params->is_controller = false;
			break;
		case 'A':
			if (!params->is_controller) {
				if (!util_convert_arg_to_uint16(
					    optarg, &params->short_addr)) {
					QLOGE("Invalid number for the controlee address.");
					return false;
				}
				if (!value_in_array(params->short_addr,
						    controlee_addresses, 2)) {
					QLOGE("Invalid address : %u for the controlee. Default address %u will be set",
					      params->short_addr,
					      controlee_addresses[0]);
					params->short_addr =
						controlee_addresses[0];
				}
			} else {
				QLOGD("Cannot change adress of the controller.");
			}
			break;
		case 'n':
			if (!util_convert_arg_to_uint16(
				    optarg, &params->max_nb_measurements)) {
				QLOGE("Invalid number for the number of measurement.");
				return false;
			}
			break;
		case 'i':
			if (!util_convert_arg_to_int32(optarg,
						       &params->interval_ms)) {
				QLOGE("Invalid number for the ranging interval.");
				return false;
			}
			break;
		case 'p':
			if (!util_convert_arg_to_uint8(
				    optarg, &params->preamble_code_index)) {
				QLOGE("Invalid number for the preamble code index.");
				return false;
			}
			break;
		case 'P': {
			uint8_t i;
			if (!util_convert_arg_to_uint8(optarg, &i) || i == 0 ||
			    i > MAX_PRF_SET_ID) {
				QLOGE("Invalid number for the PHY parameter set."
				      " Should be between 1 and %d.",
				      MAX_PRF_SET_ID);
				return false;
			}
			params->phy_params = &phy_params_set[i - 1];
			if (i <= MAX_HPRF_IN_PRF_SET_ID)
				is_hprf = true;

			break;
		}
		case 'R':
			params->report_rssi = 1;
			break;
		case 'm':
			if (!util_convert_arg_to_uint16(
				    optarg, &params->max_rr_retry)) {
				QLOGE("Invalid number for the max rr retry.");
				return false;
			}
			break;
		case 'e':
			if (!util_convert_arg_to_uint8(
				    optarg, &params->result_report_config)) {
				QLOGE("Invalid number for the report config.");
				return false;
			}
			break;
		case 'c': {
			int32_t channel_val;
			if (!util_convert_arg_to_int32(optarg, &channel_val)) {
				QLOGE("Invalid number for the RF channel.");
				return false;
			}
			params->channel = channel_val;
			if (params->channel != 5 && params->channel != 9) {
				QLOGE("Unsupported value for the RF channel, must be 5 or 9.");
				return false;
			}
			break;
		}
		case 'v':
			if (!util_convert_arg_to_uint8(optarg,
						       &params->sts_config)) {
				QLOGE("Invalid number for the STS configuration.");
				return false;
			}
			break;
		case 'l':
			if (!util_convert_arg_to_int32(
				    optarg, (int *)&params->log_level)) {
				QLOGE("Invalid number for the log level.");
				return false;
			}
			break;
		case 'd':
			params->device = optarg;
			break;
#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
		case 'N':
			params->npz_file_path = optarg;
			if (!params->npz_file_path) {
				QLOGE("Invalid array for npz file path value must not be NULL.");
				return false;
			}
			break;
		case 'M':
			params->npz_array_name = optarg;
			break;
#endif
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
			aoa_360_2d_app_usage();
			return false;
		}

	if (params->phy_params && is_hprf) {
		if (params->preamble_code_index < 25 ||
		    params->preamble_code_index > 32) {
			QLOGE("For HPRF mode preamble code index has to be in [25-32]");
			return false;
		}
	}
#endif
	return true;
}
