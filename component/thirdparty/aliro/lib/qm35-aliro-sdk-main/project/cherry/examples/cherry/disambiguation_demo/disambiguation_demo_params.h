/*
 * This file contains parameters' structure and define for disambiguation_demo sample.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <aliro_disambiguation.h>
#include <cherry/cherry.h>
#include <cherry/cherry_fira.h>
#include <stdint.h>
#include <util_common_param.h>

#define RADAR_ANT_24_SET_ID 2
#define TWR_ANT_24_SET_ID 0
#define RADAR_ANT_23_SET_ID 3
#define TWR_ANT_23_SET_ID 1

/* Default URSK key definition */
#define DEFAULT_URSK_KEY                                                      \
	{                                                                     \
		0xed, 0x07, 0xa8, 0x0d, 0x2b, 0xeb, 0x00, 0xf7, 0x85, 0xaf,   \
			0x26, 0x27, 0xc9, 0x6a, 0xe7, 0xc1, 0x18, 0x50, 0x42, \
			0x43, 0xcb, 0x2c, 0x32, 0x26, 0xb3, 0x67, 0x9d, 0xaa, \
			0x12, 0x34, 0x56, 0x78                                \
	}
#define DEFAULT_URSK_KEY_SIZE 32

#define DOORLOCK_APP_NAME "door-lock-app"

#ifdef CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT

#define DOORLOCK_APP_USAGE_HELP                                                  \
	"\nUsage: " DOORLOCK_APP_NAME " [-p N] [-o N] [-r N] [-R N]"             \
	"\n"                                                                     \
	"\nOptions:\n"                                                           \
	"\t-p N\t\tPDOA offset in degrees (default 0deg)\n"                      \
	"\t-o N\t\tDistance offset in mm (default 0mm)\n"                        \
	"\t-r N\t\tMin p_ratio threshold for front detection (default 0.0006)\n" \
	"\t-R N\t\tsecure bubble radius in cm (default 80cm) \n"                 \
	"\nExample command line:\n"                                              \
	"\tDefault config:\t\tdoor-lock-app\n"
#endif

#ifdef DOORLOCK_DUMP_CIR
/* The QM firmware returns 157 sample at most. */
#define MAX_SAMPLES_PER_CIR 157
/* In PRF64 and a 1024 preamble length, the maximum of a sample is 65536.
 * For example: "-65536-65536j,"
 * So 14 bytes per sample with comma. */
#define MAX_SAMPLE_LEN 14
/* CIR are prefixed by "CIR:". */
#define CIR_HEADER_LEN 4
#endif

struct radar_parameter {
	uint32_t burst_period_ms;
	uint16_t sweep_period_rstu;
	uint8_t sweeps_per_burst;
	uint8_t samples_per_sweep;
	uint16_t number_of_bursts;
	int16_t sweep_offset;
	uint8_t tx_profile_idx;
	enum cherry_common_preamble_duration preamble_duration;
	enum cherry_common_rframe_config rframe_config;
	uint8_t preamble_code_index;
	uint8_t ant_set_id;
#ifdef CONFIG_Q_MTI_ALGORITHM
	bool enable_mti;
#endif
	uint8_t channel;
	uint8_t session_id;
};

struct aliro_parameter {
	struct cherry_ccc_aliro_session_config
		*config[ALIRO_DISAMBIGUATION_NB_SESSION_MAX];
	uint8_t r1_antennas[2];
	uint8_t r2_antennas[2];
	uint8_t nb_aliro_session;
	uint8_t ant_set_id;
};

struct app_parameter {
	struct radar_parameter *radar_cfg;
	struct aliro_parameter *aliro_cfg;
	const char *file;
	const char *device;
	enum cherry_log_level log_level;
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	const char *config_path;
	const char *country_code;
#endif

	int16_t distance_offset; /* Value in cm. */
	int16_t pdoa_offset_q4_11; /* Value in degrees, used for disambiguation. */
	struct disambiguation_parameters disambiguation_params;
};

bool get_runtime_disambiguation_demo_param(int argc, char *argv[],
					   struct app_parameter *params);
