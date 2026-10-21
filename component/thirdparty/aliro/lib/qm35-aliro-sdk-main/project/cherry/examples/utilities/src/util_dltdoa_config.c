/*
 * Utilities for DLTDOA base configuration.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "util_dltdoa_config.h"

/*
* R0: Anchor 1 (initiator), Anchor 2,3,4,5,6,7 (Responder)
* R1: Anchor 2 (initiator), Anchor 1,3,4,5,6,7 (Responder)
* R2: Anchor 3 (initiator), Anchor 1,2,4,5,6,7 (Responder)
* R3: Anchor 4 (initiator), Anchor 1,2,3,5,6,7 (Responder)
* R7: Anchor 5 (initiator), Anchor 1,2,3,4,6,7 (Responder)
* R8: Anchor 6 (initiator), Anchor 1,2,3,4,5,7 (Responder)
* R9: Anchor 7 (initiator), Anchor 1,2,3,4,5,6 (Responder)
*/
struct cherry_fira_anchor_round_config round_conf_7_clusters[7][7] = {
	{ { 0,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR3, MAC_ADDRESS_ANCHOR4,
	      MAC_ADDRESS_ANCHOR5, MAC_ADDRESS_ANCHOR6, MAC_ADDRESS_ANCHOR7 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 2, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 3, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 7, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 8, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 9, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR3, MAC_ADDRESS_ANCHOR4,
	      MAC_ADDRESS_ANCHOR5, MAC_ADDRESS_ANCHOR6, MAC_ADDRESS_ANCHOR7 } },
	  { 2, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 3, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 7, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 8, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 9, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 2,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR4,
	      MAC_ADDRESS_ANCHOR5, MAC_ADDRESS_ANCHOR6, MAC_ADDRESS_ANCHOR7 } },
	  { 3, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 7, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 8, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 9, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 2, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 3,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR3,
	      MAC_ADDRESS_ANCHOR5, MAC_ADDRESS_ANCHOR6, MAC_ADDRESS_ANCHOR7 } },
	  { 7, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 8, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 9, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 2, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 3, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 7,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR3,
	      MAC_ADDRESS_ANCHOR4, MAC_ADDRESS_ANCHOR6, MAC_ADDRESS_ANCHOR7 } },
	  { 8, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 9, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 2, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 3, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 7, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 8,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR3,
	      MAC_ADDRESS_ANCHOR4, MAC_ADDRESS_ANCHOR5, MAC_ADDRESS_ANCHOR7 } },
	  { 9, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 2, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 3, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 7, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 8, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 9,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR3,
	      MAC_ADDRESS_ANCHOR4, MAC_ADDRESS_ANCHOR5, MAC_ADDRESS_ANCHOR6 } } }
};

/*
* R0: Anchor 1 (initiator), Anchor 2,3,4,5,6,7 (Responder)
* R1: Anchor 2 (initiator), Anchor 1,3,4,5,6,7 (Responder)
* R2: Anchor 3 (initiator), Anchor 1,2,4,5,6,7 (Responder)
* R3: Anchor 4 (initiator), Anchor 1,2,3,5,6,7 (Responder)
* R4: Anchor 5 (initiator), Anchor 1,2,3,4,6,7 (Responder)
* R5: Anchor 6 (initiator), Anchor 1,2,3,4,5,7 (Responder)
* R6: Anchor 7 (initiator), Anchor 1,2,3,4,5,6 (Responder)
*/
struct cherry_fira_anchor_round_config round_conf_7_clusters_1ms[7][7] = {
	{ { 0,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR3, MAC_ADDRESS_ANCHOR4,
	      MAC_ADDRESS_ANCHOR5, MAC_ADDRESS_ANCHOR6, MAC_ADDRESS_ANCHOR7 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 2, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 3, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 4, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 5, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 6, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR3, MAC_ADDRESS_ANCHOR4,
	      MAC_ADDRESS_ANCHOR5, MAC_ADDRESS_ANCHOR6, MAC_ADDRESS_ANCHOR7 } },
	  { 2, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 3, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 4, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 5, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 6, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 2,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR4,
	      MAC_ADDRESS_ANCHOR5, MAC_ADDRESS_ANCHOR6, MAC_ADDRESS_ANCHOR7 } },
	  { 3, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 4, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 5, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 6, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 2, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 3,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR3,
	      MAC_ADDRESS_ANCHOR5, MAC_ADDRESS_ANCHOR6, MAC_ADDRESS_ANCHOR7 } },
	  { 4, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 5, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 6, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 2, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 3, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 4,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR3,
	      MAC_ADDRESS_ANCHOR4, MAC_ADDRESS_ANCHOR6, MAC_ADDRESS_ANCHOR7 } },
	  { 5, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 6, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 2, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 3, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 4, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 5,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR3,
	      MAC_ADDRESS_ANCHOR4, MAC_ADDRESS_ANCHOR5, MAC_ADDRESS_ANCHOR7 } },
	  { 6, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 2, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 3, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 4, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 5, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 6,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    6,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR3,
	      MAC_ADDRESS_ANCHOR4, MAC_ADDRESS_ANCHOR5, MAC_ADDRESS_ANCHOR6 } } }
};

struct dl_tdoa_config_light dltdoa_multi_configs[7] = {
	{
		.device_mac_address = MAC_ADDRESS_ANCHOR1,
		.round_config = round_conf_7_clusters[0],
		.n_rounds = 7,
	},
	{
		.device_mac_address = MAC_ADDRESS_ANCHOR2,
		.round_config = round_conf_7_clusters[1],
		.n_rounds = 7,
	},
	{
		.device_mac_address = MAC_ADDRESS_ANCHOR3,
		.round_config = round_conf_7_clusters[2],
		.n_rounds = 7,
	},
	{
		.device_mac_address = MAC_ADDRESS_ANCHOR4,
		.round_config = round_conf_7_clusters[3],
		.n_rounds = 7,
	},
	{
		.device_mac_address = MAC_ADDRESS_ANCHOR5,
		.round_config = round_conf_7_clusters[4],
		.n_rounds = 7,
	},
	{
		.device_mac_address = MAC_ADDRESS_ANCHOR6,
		.round_config = round_conf_7_clusters[5],
		.n_rounds = 7,
	},
	{
		.device_mac_address = MAC_ADDRESS_ANCHOR7,
		.round_config = round_conf_7_clusters[6],
		.n_rounds = 7,
	},
};

const struct cherry_fira_anchor_location def_locations[] = {
	{
		.type = CHERRY_FIRA_ANCHOR_LOCATION_TYPE_NONE,
	},
	{ .type = CHERRY_FIRA_ANCHOR_LOCATION_TYPE_WGS84,
	  .data = { .wgs84 = { .latitude = 0x3378a9efULL,
			       .longitude = 0x07c30271ULL,
			       .altitude = 0x00000831ULL } } },
	{ .type = CHERRY_FIRA_ANCHOR_LOCATION_TYPE_REL,
	  .data = { .relative = { .x = 100, .y = 200, .z = 300 } } },
	{ .type = CHERRY_FIRA_ANCHOR_LOCATION_TYPE_WGS84_Z_EXT,
	  .data = { .wgs84_z_ext = { .latitude = 0x3378a9efULL,
				     .longitude = 0x07c30271ULL,
				     .altitude = 0x00000831ULL,
				     .floor = 0x0001,
				     .moveable = CHERRY_FIRA_ANCHOR_MOVABLE_YES,
				     .height = 0x00000001,
				     .height_uncertainty = 0 } } },
	{ .type = CHERRY_FIRA_ANCHOR_LOCATION_TYPE_REL_Z_EXT,
	  .data = { .relative_z_ext = { .x = 100,
					.y = 200,
					.z = 300,
					.floor = 0x0001,
					.moveable =
						CHERRY_FIRA_ANCHOR_MOVABLE_NO,
					.height = 0x00000001,
					.height_uncertainty = 1 } } },
	{ .type = CHERRY_FIRA_ANCHOR_LOCATION_TYPE_REL_GRAVITY_ALIGNED,
	  .data = { .relative_gravity_aligned = { .x = 100,
						  .y = 200,
						  .z = 300 } } },
	{ .type = CHERRY_FIRA_ANCHOR_LOCATION_TYPE_REL_Z_EXT_GRAVITY_ALIGNED,
	  .data = { .relative_z_ext = { .x = 100,
					.y = 200,
					.z = 300,
					.floor = 0x0001,
					.moveable =
						CHERRY_FIRA_ANCHOR_MOVABLE_YES,
					.height = 0x00000001,
					.height_uncertainty = 0 } } }
};

/*
* R0: Anchor 1 (initiator), Anchor 2,3 (Responder)
* R1: Anchor 2 (initiator), Anchor 1,3 (Responder)
* R9: Anchor 3 (initiator), Anchor 1,2 (Responder)
*/
struct cherry_fira_anchor_round_config round_conf_3_clusters[3][3] = {
	{ { 0,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    2,
	    { MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR3 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 9, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    2,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR3 } },
	  { 9, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 9,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    2,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR2 } } }
};

/*
* R0: Anchor 1 (initiator), Anchor 2,3 (Responder)
* R1: Anchor 2 (initiator), Anchor 1,3 (Responder)
* R6: Anchor 3 (initiator), Anchor 1,2 (Responder)
*/
struct cherry_fira_anchor_round_config round_conf_3_clusters_1ms[3][3] = {
	{ { 0,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    2,
	    { MAC_ADDRESS_ANCHOR2, MAC_ADDRESS_ANCHOR3 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 6, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    2,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR3 } },
	  { 6, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } } },
	{ { 0, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 1, CHERRY_FIRA_ANCHOR_ROLE_RESPONDER, 0, { 0 } },
	  { 6,
	    CHERRY_FIRA_ANCHOR_ROLE_INITIATOR,
	    2,
	    { MAC_ADDRESS_ANCHOR1, MAC_ADDRESS_ANCHOR2 } } }
};

struct dl_tdoa_config_light dltdoa_multi_configs_ci[3] = {
	{
		.device_mac_address = MAC_ADDRESS_ANCHOR1,
		.round_config = round_conf_3_clusters[0],
		.n_rounds = 3,
	},
	{
		.device_mac_address = MAC_ADDRESS_ANCHOR2,
		.round_config = round_conf_3_clusters[1],
		.n_rounds = 3,
	},
	{
		.device_mac_address = MAC_ADDRESS_ANCHOR3,
		.round_config = round_conf_3_clusters[2],
		.n_rounds = 3,
	},
};
