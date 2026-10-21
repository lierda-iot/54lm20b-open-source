/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include "aliro_uwb_adapter_private.h"
#include "aliro_uwb_msg_builder.h"
#include "aliro_uwb_msg_parser.h"
#include "aliro_uwb_msg_spec.h"

#include <aliro_uwb_adapter/aliro_uwb_session.h>
#include <stdint.h>

/* Convert a hopping bitmask CCC format to FiRa format. */
#define CCC_2_FIRA_BITMASK_FORMAT(value) (value >> 3)

/* Convert a hopping bitmask FiRa format to CCC format. */
#define FIRA_2_CCC_BITMASK_FORMAT(value) (value << 3)

/* Hopping mode capabilities bitmask definition in CCC format. */
#define HOPPING_CAPS_AES_SUPPORT 1 << 0
#define HOPPING_CAPS_DEFAULT_SUPPORT 1 << 1
#define HOPPING_CAPS_ADAPTIVE_SUPPORT 1 << 2
#define HOPPING_CAPS_CONTINUOUS_SUPPORT 1 << 3
#define HOPPING_CAPS_NO_HOPPING_SUPPORT 1 << 4

/* Combination of hopping capabilities defining hopping modes. */
#define HOPPING_MODE_2_CAPS_CONTINUOUS_AES_BITMASK \
	HOPPING_CAPS_CONTINUOUS_SUPPORT | HOPPING_CAPS_AES_SUPPORT
#define HOPPING_MODE_2_CAPS_CONTINUOUS_DEFAULT_BITMASK \
	HOPPING_CAPS_CONTINUOUS_SUPPORT | HOPPING_CAPS_DEFAULT_SUPPORT
#define HOPPING_MODE_2_CAPS_ADAPTIVE_AES_BITMASK \
	HOPPING_CAPS_ADAPTIVE_SUPPORT | HOPPING_CAPS_AES_SUPPORT
#define HOPPING_MODE_2_CAPS_ADAPTIVE_DEFAULT_BITMASK \
	HOPPING_CAPS_ADAPTIVE_SUPPORT | HOPPING_CAPS_DEFAULT_SUPPORT
#define HOPPING_MODE_2_CAPS_NO_HOPPING_BITMASK HOPPING_CAPS_NO_HOPPING_SUPPORT

uint8_t aliro_uwb_msg_get_protocol_header(uint8_t *bytestream);
uint8_t aliro_uwb_msg_get_message_id(uint8_t *bytestream);
uint16_t aliro_uwb_msg_get_payload_length(uint8_t *bytestream);
enum aliro_uwb_err aliro_uwb_msg_process_ranging(struct aliro_uwb_session *session,
						 struct aliro_uwb_message *message);
enum aliro_uwb_err aliro_uwb_msg_process_notification(struct aliro_uwb_session *session,
						      struct aliro_uwb_message *message);
struct aliro_uwb_message *aliro_uwb_msg_build_m1(struct aliro_uwb_session *session);
struct aliro_uwb_message *aliro_uwb_msg_build_m3(struct aliro_uwb_session *session);
struct aliro_uwb_message *
aliro_uwb_msg_build_suspend_resume_request(struct aliro_uwb_session *session, bool suspend);
struct aliro_uwb_message *aliro_uwb_msg_build_general_error(struct aliro_uwb_session *session,
							    uint8_t error_attribute_id);
void aliro_uwb_msg_free(struct aliro_uwb_message *message);
