/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <aliro_uwb_adapter/aliro_uwb_adapter.h>
#include <aliro_uwb_adapter/aliro_uwb_session.h>

void aliro_dump_message(struct aliro_uwb_message *message);

struct aliro_uwb_message *build_initiate_ranging_message();

struct aliro_uwb_message *
build_m2(uint16_t config_id, uint8_t pulse_shape_combo, uint8_t channel_bitmask,
	 uint32_t sync_code_index_bitmask, uint8_t ran_multiplier,
	 uint8_t slot_bitmask, uint8_t hopping_config_bitmask);

struct aliro_uwb_message *build_m4(uint32_t sts_index0, uint64_t uwb_time0,
				   uint8_t hop_mode_key[4],
				   uint8_t sync_code_index);

struct aliro_uwb_message *build_suspend_request_message(uint32_t session_id);

struct aliro_uwb_message *build_suspend_response_message(uint8_t status);

struct aliro_uwb_message *build_resume_response_message(uint32_t sts_index0,
							uint64_t uwb_time0);
