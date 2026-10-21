/*
 * This file contains parameters' parsing for disambiguation_demo sample.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "disambiguation_demo_params.h"

#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif
#include <unistd.h>
#include <util_convert.h>
#include <util_log.h>
#ifdef CONFIG_CHERRY_EXAMPLES_ZEPHYR
#include <getopt.h>
#endif

#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT
#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
#define OPTSTR "hl:d:p:o:c:r:b:f:n:s:"
#else
#define OPTSTR "hl:d:p:o:c:r:b:f:n:s:a:B:R:N"
#endif

static void disambiguation_demo_usage(void)
{
	QLOGD("%s", DOORLOCK_APP_USAGE_HELP);
}

#endif

bool util_convert_arg_to_float(const char *str, float *out)
{
	char *endptr;
	float value = strtof(str, &endptr);

	if (*endptr != '\0') {
		return false;
	}
	*out = value;
	return true;
}

bool get_runtime_disambiguation_demo_param(int argc, char *argv[],
					   struct app_parameter *params)
{
#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT
	int opt;

#ifdef CONFIG_CHERRY_EXAMPLES_ZEPHYR
	/* On zephyr, getopt must be reseted between multiple calls. */
	getopt_init();
#endif
	while ((opt = getopt(argc, argv, OPTSTR)) != -1)
		switch (opt) {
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
		case 'p':
			float pdoa_offset = 0;
			if (!util_convert_arg_to_float(optarg, &pdoa_offset)) {
				QLOGE("Invalid value for the PDOA offset.");
				return false;
			}
			params->pdoa_offset_q4_11 =
				(int16_t)(M_PI * pdoa_offset / 180 * 2048);
			break;
		case 'o':
			if (!util_convert_arg_to_int16(
				    optarg, &params->distance_offset)) {
				QLOGE("Invalid value for the distance offset.");
				return false;
			}
			break;
		case 'c':
			if (!util_convert_arg_to_int32(
				    optarg, &params->disambiguation_params
						     .max_cir_threshold)) {
				QLOGE("Invalid value for the max CIR threshold.");
				return false;
			}
			break;
		case 'r':
			if (!util_convert_arg_to_float(
				    optarg, &params->disambiguation_params
						     .p_ratio_threshold)) {
				QLOGE("Invalid value for the p_ratio threshold.");
				return false;
			}
			break;
		case 'b':
			if (!util_convert_arg_to_int32(
				    optarg, &params->disambiguation_params
						     .nb_blocks_threshold)) {
				QLOGE("Invalid value for the max blocks threshold.");
				return false;
			}
			break;
		case 'f':
			if (!util_convert_arg_to_int32(
				    optarg, &params->disambiguation_params
						     .radar_distance)) {
				QLOGE("Invalid value for the radar distance.");
				return false;
			}
			break;
		case 'n':
			if (!util_convert_arg_to_int32(
				    optarg, &params->disambiguation_params
						     .noise_threshold)) {
				QLOGE("Invalid value for the noise threshold.");
				return false;
			}
			break;
		case 's':
			if (!util_convert_arg_to_int32(
				    optarg, &params->disambiguation_params
						     .shadow_noise_threshold)) {
				QLOGE("Invalid value for the shadow noise threshold.");
				return false;
			}
			break;
		case 'a':
			int antenna = 0;
			if (!util_convert_arg_to_int32(optarg, &antenna)) {
				QLOGE("Invalid value for the antenna.");
				return false;
			}
			if (antenna == 23) {
				params->radar_cfg->ant_set_id =
					RADAR_ANT_23_SET_ID;
				params->aliro_cfg->ant_set_id =
					TWR_ANT_23_SET_ID;
			} else if (antenna == 24) {
				params->radar_cfg->ant_set_id =
					RADAR_ANT_24_SET_ID;
				params->aliro_cfg->ant_set_id =
					TWR_ANT_24_SET_ID;
			} else {
				QLOGE("Invalid antenna value, must be 23 or 24.");
				return false;
			}
			break;
		case 'B':
			int blind_distance_cm = 0;
			if (!util_convert_arg_to_int32(optarg,
						       &blind_distance_cm)) {
				QLOGE("Invalid value for the blind distance.");
				return false;
			}
			params->disambiguation_params.blind_distance =
				blind_distance_cm;
			break;
		case 'R':
			int secure_bubble_radius_cm = 0;
			if (!util_convert_arg_to_int32(
				    optarg, &secure_bubble_radius_cm)) {
				QLOGE("Invalid value for the secure bubble radius.");
				return false;
			}
			params->disambiguation_params.secure_bubble_radius =
				secure_bubble_radius_cm;
			break;
		case 'N':
			int nb_aliro_session = 0;
			if ((!util_convert_arg_to_int32(optarg,
							&nb_aliro_session)) ||
			    (nb_aliro_session == 0) ||
			    (nb_aliro_session >
			     ALIRO_DISAMBIGUATION_NB_SESSION_MAX)) {
				QLOGE("Invalid value for the number of aliro session.");
				return false;
			}
			params->aliro_cfg->nb_aliro_session = nb_aliro_session;
			break;
		case 'h':
		default:
			disambiguation_demo_usage();
			return false;
		}
#endif
	return true;
}
