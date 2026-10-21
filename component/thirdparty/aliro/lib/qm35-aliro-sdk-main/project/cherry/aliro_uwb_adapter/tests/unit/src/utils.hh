/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <gtest/gtest.h>

using testing::AllOf;
using testing::Field;

#define DIAG_CONFIG_EQ(cfg)                                                           \
	AllOf(Field(&cherry_common_diag_cfg::extra_status, (cfg).extra_status),       \
	      Field(&cherry_common_diag_cfg::aoa, (cfg).aoa),                         \
	      Field(&cherry_common_diag_cfg::cfo, (cfg).cfo),                         \
	      Field(&cherry_common_diag_cfg::emitter_addr, (cfg).emitter_addr),       \
	      Field(&cherry_common_diag_cfg::seg_metrics, (cfg).seg_metrics),         \
	      Field(&cherry_common_diag_cfg::cirs, (cfg).cirs),                       \
	      Field(&cherry_common_diag_cfg::timestamp, (cfg).timestamp),             \
	      Field(&cherry_common_diag_cfg::rssi, (cfg).rssi),                       \
	      Field(&cherry_common_diag_cfg::rx_path, (cfg).rx_path),                 \
	      Field(&cherry_common_diag_cfg::rx_debugging, (cfg).rx_debugging),       \
	      Field(&cherry_common_diag_cfg::fira_msg_id, (cfg).fira_msg_id),         \
	      Field(&cherry_common_diag_cfg::cir_window_size, (cfg).cir_window_size), \
	      Field(&cherry_common_diag_cfg::cir_window_fp_offset, (cfg).cir_window_fp_offset))
