/*
 * Header file for chip calibration.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <cherry/cherry.h>

static const uint8_t
	util_calib_QM35825_torus_360AoA_ant_0_ch_5_ref_frame_0_tx_power_index[] = {
		0x20, 0x20, 0x20, 0x20
	};
static const uint8_t
	util_calib_QM35825_torus_360AoA_ant_0_ch_9_ref_frame_0_tx_power_index[] = {
		0x30, 0x30, 0x30, 0x30
	};
static const int8_t util_calib_QM35825_torus_360AoA_ant_pair_0_ant_paths[] = {
	2, 1
};
static const int8_t util_calib_QM35825_torus_360AoA_ant_pair_1_ant_paths[] = {
	3, 1
};
static const int8_t util_calib_QM35825_torus_360AoA_ant_pair_2_ant_paths[] = {
	3, 2
};
static const int8_t util_calib_QM35825_torus_360AoA_ant_set_1_rx_ants[] = { 0,
									    1,
									    2 };
static const int8_t util_calib_QM35825_torus_360AoA_ant_set_1_tx_ant_paths[] = {
	0, -1
};
static const int16_t util_calib_QM35825_torus_360AoA_pdoa_lut_0_data[][2] = {
	{ -5115, -3216 }, { -5160, -3002 }, { -5141, -2788 }, { -5008, -2573 },
	{ -4787, -2359 }, { -4519, -2144 }, { -4325, -1930 }, { -3942, -1715 },
	{ -3686, -1501 }, { -3431, -1286 }, { -3175, -1072 }, { -2887, -857 },
	{ -2432, -643 },  { -1860, -428 },  { -1224, -214 },  { 0, 0 },
	{ 589, 214 },	  { 1219, 428 },    { 1841, 643 },    { 2439, 857 },
	{ 3011, 1072 },	  { 3383, 1286 },   { 3664, 1501 },   { 3800, 1715 },
	{ 3828, 1930 },	  { 3820, 2144 },   { 3859, 2359 },   { 4032, 2573 },
	{ 4226, 2788 },	  { 4502, 3002 },   { 4861, 3216 }
};
static const int16_t util_calib_QM35825_torus_360AoA_pdoa_lut_1_data[][2] = {
	{ -6404, -3216 }, { -6252, -3002 }, { -6158, -2788 }, { -6013, -2573 },
	{ -5836, -2359 }, { -5632, -2144 }, { -5413, -1930 }, { -5179, -1715 },
	{ -4936, -1501 }, { -4678, -1286 }, { -4404, -1072 }, { -4217, -857 },
	{ -3813, -643 },  { -3343, -428 },  { -2796, -214 },  { 0, 0 },
	{ 662, 214 },	  { 1287, 428 },    { 1871, 643 },    { 2430, 857 },
	{ 2971, 1072 },	  { 3433, 1286 },   { 3894, 1501 },   { 4316, 1715 },
	{ 4754, 1930 },	  { 5127, 2144 },   { 5462, 2359 },   { 5770, 2573 },
	{ 6080, 2788 },	  { 6252, 3002 },   { 6655, 3216 }
};

static const struct cherry_calib_key util_calib_QM35825_torus_360AoA_keys[] = {
	CHERRY_CALIB_UINT8("alternate_pulse_shape", 0x0),
	CHERRY_CALIB_UINT32("ant0.ch5.ant_delay", 0x0000401A),
	CHERRY_CALIB_NUMBER_ARRAY_1D(
		"ant0.ch5.ref_frame0.tx_power_index",
		util_calib_QM35825_torus_360AoA_ant_0_ch_5_ref_frame_0_tx_power_index),
	CHERRY_CALIB_UINT32("ant0.ch9.ant_delay", 0x00004010),
	CHERRY_CALIB_NUMBER_ARRAY_1D(
		"ant0.ch9.ref_frame0.tx_power_index",
		util_calib_QM35825_torus_360AoA_ant_0_ch_9_ref_frame_0_tx_power_index),
	CHERRY_CALIB_UINT8("ant0.ext_sw_cfg", 0x00),
	CHERRY_CALIB_BOOL("ant0.lna", true),
	CHERRY_CALIB_UINT8("ant0.port", 0x2),
	CHERRY_CALIB_UINT8("ant0.transceiver", 0x0),
	CHERRY_CALIB_UINT32("ant1.ch5.ant_delay", 0x0000401A),
	CHERRY_CALIB_UINT32("ant1.ch9.ant_delay", 0x00004010),
	CHERRY_CALIB_UINT8("ant1.ext_sw_cfg", 0x00),
	CHERRY_CALIB_BOOL("ant1.lna", true),
	CHERRY_CALIB_UINT8("ant1.port", 0x2),
	CHERRY_CALIB_UINT8("ant1.transceiver", 0x2),
	CHERRY_CALIB_UINT32("ant2.ch5.ant_delay", 0x0000401A),
	CHERRY_CALIB_UINT32("ant2.ch9.ant_delay", 0x00004010),
	CHERRY_CALIB_UINT8("ant2.ext_sw_cfg", 0x00),
	CHERRY_CALIB_BOOL("ant2.lna", true),
	CHERRY_CALIB_UINT8("ant2.port", 0x3),
	CHERRY_CALIB_UINT8("ant2.transceiver", 0x1),
	CHERRY_CALIB_UINT32("ant3.ch5.ant_delay", 0x0000401A),
	CHERRY_CALIB_UINT32("ant3.ch9.ant_delay", 0x00004010),
	CHERRY_CALIB_UINT8("ant3.ext_sw_cfg", 0x00),
	CHERRY_CALIB_BOOL("ant3.lna", true),
	CHERRY_CALIB_UINT8("ant3.port", 0x4),
	CHERRY_CALIB_UINT8("ant3.transceiver", 0x1),
	CHERRY_CALIB_NUMBER_ARRAY_1D(
		"ant_pair0.ant_paths",
		util_calib_QM35825_torus_360AoA_ant_pair_0_ant_paths),
	CHERRY_CALIB_UINT8("ant_pair0.axis", 0x0),
	CHERRY_CALIB_INT8("ant_pair0.ch5.pdoa.lut_id", 0x00),
	CHERRY_CALIB_INT16("ant_pair0.ch5.pdoa.offset", 0x0000),
	CHERRY_CALIB_INT8("ant_pair0.ch9.pdoa.lut_id", 0x01),
	CHERRY_CALIB_INT16("ant_pair0.ch9.pdoa.offset", 0x0000),
	CHERRY_CALIB_NUMBER_ARRAY_1D(
		"ant_pair1.ant_paths",
		util_calib_QM35825_torus_360AoA_ant_pair_1_ant_paths),
	CHERRY_CALIB_UINT8("ant_pair1.axis", 0x1),
	CHERRY_CALIB_INT8("ant_pair1.ch5.pdoa.lut_id", 0x00),
	CHERRY_CALIB_INT16("ant_pair1.ch5.pdoa.offset", 0x0000),
	CHERRY_CALIB_INT8("ant_pair1.ch9.pdoa.lut_id", 0x01),
	CHERRY_CALIB_INT16("ant_pair1.ch9.pdoa.offset", 0x0000),
	CHERRY_CALIB_NUMBER_ARRAY_1D(
		"ant_pair2.ant_paths",
		util_calib_QM35825_torus_360AoA_ant_pair_2_ant_paths),
	CHERRY_CALIB_UINT8("ant_pair2.axis", 0x2),
	CHERRY_CALIB_INT8("ant_pair2.ch5.pdoa.lut_id", 0x00),
	CHERRY_CALIB_INT16("ant_pair2.ch5.pdoa.offset", 0x0000),
	CHERRY_CALIB_INT8("ant_pair2.ch9.pdoa.lut_id", 0x01),
	CHERRY_CALIB_INT16("ant_pair2.ch9.pdoa.offset", 0x0000),
	CHERRY_CALIB_UINT8("ant_set1.nb_rx_ants", 0x03),
	CHERRY_CALIB_NUMBER_ARRAY_1D(
		"ant_set1.rx_ants",
		util_calib_QM35825_torus_360AoA_ant_set_1_rx_ants),
	CHERRY_CALIB_BOOL("ant_set1.rx_ants_are_pairs", true),
	CHERRY_CALIB_NUMBER_ARRAY_1D(
		"ant_set1.tx_ant_paths",
		util_calib_QM35825_torus_360AoA_ant_set_1_tx_ant_paths),
	CHERRY_CALIB_UINT8("ant_set1.tx_power_control", 0x03),
	CHERRY_CALIB_UINT8("ch5.pll_locking_code", 0x01),
	CHERRY_CALIB_BOOL("ch5.wifi_coex_enabled", false),
	CHERRY_CALIB_UINT8("ch9.pll_locking_code", 0x01),
	CHERRY_CALIB_BOOL("ch9.wifi_coex_enabled", false),
	CHERRY_CALIB_BOOL("debug.pa_enabled", false),
	CHERRY_CALIB_UINT32("debug.tx_power", 0xFEFEFEFE),
	CHERRY_CALIB_NUMBER_ARRAY_2D(
		"pdoa_lut0.data",
		util_calib_QM35825_torus_360AoA_pdoa_lut_0_data),
	CHERRY_CALIB_NUMBER_ARRAY_2D(
		"pdoa_lut1.data",
		util_calib_QM35825_torus_360AoA_pdoa_lut_1_data),
	CHERRY_CALIB_UINT8("wifi_coex_mode", 0x0),
	CHERRY_CALIB_UINT8("xtal_trim", 0x28),
};

static const struct cherry_calib util_calib_QM35825_torus_360AoA = {
	.n_keys = sizeof(util_calib_QM35825_torus_360AoA_keys) /
		  sizeof(util_calib_QM35825_torus_360AoA_keys[0]),
	.keys = util_calib_QM35825_torus_360AoA_keys,
};
