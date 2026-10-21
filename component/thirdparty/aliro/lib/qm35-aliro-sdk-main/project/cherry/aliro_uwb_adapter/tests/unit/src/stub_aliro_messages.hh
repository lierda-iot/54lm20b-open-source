/**
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 *
 */

#pragma once
extern "C" {
#include "../src/aliro_uwb_msg_builder.h"
#include "../src/aliro_uwb_msg_spec.h"

#include <aliro_uwb_adapter/aliro_uwb_session.h>
}

/* Current msg building API requires prior knowledge of the payload size. Message size
are fixed they can be defined here for convenience. */
static constexpr uint16_t payload_size(const size_t param_count, const size_t param_size)
{
	return param_size + ALIRO_ATTRIBUTE_HEADER_LENGTH * param_count;
}

static constexpr uint16_t m2_payload_size = payload_size(7, 11);
static constexpr uint16_t m4_payload_size = payload_size(4, 17);
static constexpr uint16_t suspend_request_payload_size = payload_size(1, 4);
static constexpr uint16_t suspend_response_payload_size = payload_size(1, 1);
static constexpr uint16_t resume_request_payload_size = payload_size(1, 4);
static constexpr uint16_t resume_response_payload_size = payload_size(2, 12);
static constexpr uint16_t general_error_payload_size = payload_size(1, 1);

static constexpr uint16_t DEFAULT_UWB_CONFIG_ID = 0x0000;
static constexpr uint8_t DEFAULT_PULSE_SHAPE_COMBO = 0x00;
static constexpr uint8_t DEFAULT_CHANNEL_BITMASK = 0x01;
static constexpr uint32_t DEFAULT_SYNC_CODE_INDEX_BITMASK = 0x00000F00;
static constexpr uint8_t DEFAULT_RAN_MULTIPLIER = 0x01;
static constexpr uint8_t DEFAULT_SLOT_BITMASK = 0x7C;
static constexpr uint8_t DEFAULT_HOPPING_CONFIGURATION_BITMASK = 0x90;
static constexpr uint8_t DEFAULT_VENDOR = 0x01;

inline struct aliro_uwb_msg_builder
get_m2_builder(uint16_t payload_size, uint16_t uwb_config_id = DEFAULT_UWB_CONFIG_ID,
	       uint8_t pulse_shape_combo = DEFAULT_PULSE_SHAPE_COMBO,
	       uint8_t channel_bitmask = DEFAULT_CHANNEL_BITMASK,
	       uint32_t sync_code_index_bitmask = DEFAULT_SYNC_CODE_INDEX_BITMASK,
	       uint8_t ran_multiplier = DEFAULT_RAN_MULTIPLIER,
	       uint8_t slot_bitmask = DEFAULT_SLOT_BITMASK,
	       uint8_t hopping_configuration_bitmask = DEFAULT_HOPPING_CONFIGURATION_BITMASK,
	       uint8_t vendor = DEFAULT_VENDOR)
{
	struct aliro_uwb_msg_builder builder;

	aliro_uwb_msg_alloc(&builder, payload_size);
	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_UWB_RANGING_SERVICE,
				 ALIRO_UWB_MESSAGE_SETUP_M2, payload_size);
	aliro_uwb_msg_add_16bit_attribute(
		&builder, ALIRO_UWB_RANGING_SERVICE_ATTR_CONFIGURATION_IDENTIFIER, uwb_config_id);
	aliro_uwb_msg_add_8bit_attribute(&builder, ALIRO_UWB_RANGING_SERVICE_ATTR_PULSE_SHAPE_COMBO,
					 pulse_shape_combo);
	aliro_uwb_msg_add_8bit_attribute(&builder, ALIRO_UWB_RANGING_SERVICE_ATTR_CHANNEL_BITMASK,
					 channel_bitmask);
	aliro_uwb_msg_add_32bit_attribute(&builder,
					  ALIRO_UWB_RANGING_SERVICE_ATTR_SYNC_CODE_INDEX_BITMASK,
					  sync_code_index_bitmask);
	aliro_uwb_msg_add_8bit_attribute(&builder, ALIRO_UWB_RANGING_SERVICE_ATTR_RAN_MULTIPLIER,
					 ran_multiplier);
	aliro_uwb_msg_add_8bit_attribute(&builder, ALIRO_UWB_RANGING_SERVICE_ATTR_SLOT_BITMASK,
					 slot_bitmask);
	aliro_uwb_msg_add_8bit_attribute(
		&builder, ALIRO_UWB_RANGING_SERVICE_ATTR_HOPPING_CONFIGURATION_BITMASK,
		hopping_configuration_bitmask);

	return builder;
}

inline struct aliro_uwb_message *
build_m2_message(uint16_t uwb_config_id = DEFAULT_UWB_CONFIG_ID,
		 uint8_t pulse_shape_combo = DEFAULT_PULSE_SHAPE_COMBO,
		 uint8_t channel_bitmask = DEFAULT_CHANNEL_BITMASK,
		 uint32_t sync_code_index_bitmask = DEFAULT_SYNC_CODE_INDEX_BITMASK,
		 uint8_t ran_multiplier = DEFAULT_RAN_MULTIPLIER,
		 uint8_t slot_bitmask = DEFAULT_SLOT_BITMASK,
		 uint8_t hopping_configuration_bitmask = DEFAULT_HOPPING_CONFIGURATION_BITMASK,
		 uint8_t vendor = DEFAULT_VENDOR)
{
	return get_m2_builder(m2_payload_size, uwb_config_id, pulse_shape_combo, channel_bitmask,
			      sync_code_index_bitmask, ran_multiplier, slot_bitmask,
			      hopping_configuration_bitmask, vendor)
		.message;
}

inline struct aliro_uwb_message *build_m4_message(uint32_t sts_index = 0x00000000,
						  uint64_t uwb_time = 0x0000000000000000,
						  uint32_t hop_mode_key = 0x00000000,
						  uint8_t sync_code_index = 0x00,
						  uint8_t vendor = 0x01)
{
	struct aliro_uwb_msg_builder builder;

	aliro_uwb_msg_alloc(&builder, m4_payload_size);
	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_UWB_RANGING_SERVICE,
				 ALIRO_UWB_MESSAGE_SETUP_M4, m4_payload_size);
	aliro_uwb_msg_add_32bit_attribute(&builder, ALIRO_UWB_RANGING_SERVICE_ATTR_STS_INDEX0,
					  sts_index);
	aliro_uwb_msg_add_64bit_attribute(&builder, ALIRO_UWB_RANGING_SERVICE_ATTR_UWB_TIME0,
					  uwb_time);
	aliro_uwb_msg_add_32bit_attribute(&builder, ALIRO_UWB_RANGING_SERVICE_ATTR_HOP_MODE_KEY,
					  hop_mode_key);
	aliro_uwb_msg_add_8bit_attribute(&builder, ALIRO_UWB_RANGING_SERVICE_ATTR_SYNC_CODE_INDEX,
					 sync_code_index);

	return builder.message;
}

inline struct aliro_uwb_message *build_suspend_request_message(uint32_t session_id)
{
	struct aliro_uwb_msg_builder builder;
	aliro_uwb_msg_alloc(&builder, suspend_request_payload_size);
	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_UWB_RANGING_SERVICE,
				 ALIRO_UWB_MESSAGE_SUSPEND_REQUEST, suspend_request_payload_size);
	aliro_uwb_msg_add_session_id(&builder, session_id);

	return builder.message;
}

inline struct aliro_uwb_message *build_suspend_response_message(char status)
{
	struct aliro_uwb_msg_builder builder;

	aliro_uwb_msg_alloc(&builder, suspend_response_payload_size);
	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_UWB_RANGING_SERVICE,
				 ALIRO_UWB_MESSAGE_SUSPEND_RESPONSE, suspend_response_payload_size);
	aliro_uwb_msg_add_status(&builder, status);

	return builder.message;
}

inline struct aliro_uwb_message *build_resume_request_message(uint32_t session_id)
{
	struct aliro_uwb_msg_builder builder;

	aliro_uwb_msg_alloc(&builder, resume_request_payload_size);
	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_UWB_RANGING_SERVICE,
				 ALIRO_UWB_MESSAGE_RESUME_REQUEST, resume_request_payload_size);
	aliro_uwb_msg_add_session_id(&builder, session_id);

	return builder.message;
}

inline struct aliro_uwb_message *
build_resume_response_message(uint32_t sts0 = 0x00000000, uint64_t uwb_time0 = 0x0000000000000000)
{
	struct aliro_uwb_msg_builder builder;

	aliro_uwb_msg_alloc(&builder, resume_response_payload_size);
	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_UWB_RANGING_SERVICE,
				 ALIRO_UWB_MESSAGE_RESUME_RESPONSE, resume_response_payload_size);
	aliro_uwb_msg_add_32bit_attribute(&builder, ALIRO_UWB_RANGING_SERVICE_ATTR_STS_INDEX0,
					  sts0);
	aliro_uwb_msg_add_64bit_attribute(&builder, ALIRO_UWB_RANGING_SERVICE_ATTR_UWB_TIME0,
					  uwb_time0);

	return builder.message;
}

inline struct aliro_uwb_message *build_session_busy_message()
{
	struct aliro_uwb_msg_builder builder;

	aliro_uwb_msg_alloc(&builder, ALIRO_ATTRIBUTE_HEADER_LENGTH);
	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_NOTIFICATION,
				 ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT,
				 ALIRO_ATTRIBUTE_HEADER_LENGTH);
	aliro_uwb_msg_add_empty_attribute(&builder, ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_BUSY);
	return builder.message;
}

inline struct aliro_uwb_message *build_session_general_error_message(uint8_t reason = 0x00)
{
	struct aliro_uwb_msg_builder builder;

	aliro_uwb_msg_alloc(&builder, general_error_payload_size);
	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_NOTIFICATION,
				 ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT, general_error_payload_size);
	aliro_uwb_msg_add_8bit_attribute(
		&builder, ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_GENERAL_ERROR, reason);

	return builder.message;
}

inline struct aliro_uwb_message *build_reader_descriptor_message()
{
	struct aliro_uwb_msg_builder builder;

	aliro_uwb_msg_alloc(&builder, ALIRO_ATTRIBUTE_HEADER_LENGTH);
	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_NOTIFICATION,
				 ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT,
				 ALIRO_ATTRIBUTE_HEADER_LENGTH);

	aliro_uwb_msg_add_empty_attribute(
		&builder, ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_READER_DESCRIPTOR);

	return builder.message;
}

inline static struct aliro_uwb_message *build_ranging_notification_with_attribute(
	enum aliro_uwb_message_notification_ranging_attribute attr)
{
	struct aliro_uwb_msg_builder builder;

	aliro_uwb_msg_alloc(&builder, ALIRO_ATTRIBUTE_HEADER_LENGTH);
	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_NOTIFICATION,
				 ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING,
				 ALIRO_ATTRIBUTE_HEADER_LENGTH);

	aliro_uwb_msg_add_empty_attribute(&builder, attr);

	return builder.message;
}

inline struct aliro_uwb_message *build_ranging_init_message()
{
	return build_ranging_notification_with_attribute(
		ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING);
}

inline struct aliro_uwb_message *build_setup_later_message()
{
	return build_ranging_notification_with_attribute(
		ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING_SETUP_LATER);
}

inline struct aliro_uwb_message *build_resume_later_message()
{
	return build_ranging_notification_with_attribute(
		ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING_RESUME_LATER);
}

inline struct aliro_uwb_message *build_ranging_resume_message()
{
	return build_ranging_notification_with_attribute(
		ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING_RESUME);
}

inline struct aliro_uwb_message *build_ranging_session_suspended_message()
{
	return build_ranging_notification_with_attribute(
		ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_RANGING_SUSPENDED);
}

inline struct aliro_uwb_message *build_reader_status_changed_message(uint8_t source, uint8_t status)
{
	struct aliro_uwb_msg_builder builder;

	uint16_t status_payload_size = payload_size(1, 2);

	aliro_uwb_msg_alloc(&builder, status_payload_size);
	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_NOTIFICATION,
				 ALIRO_UWB_MESSAGE_NOTIFICATION_READER_STATUS_CHANGED,
				 status_payload_size);

	aliro_uwb_msg_add_16bit_attribute(&builder, 0, (uint16_t)(source << 8 | status));

	return builder.message;
}

inline struct aliro_uwb_message *build_reader_status_ap_completed_message(char caps, char status)
{
	struct aliro_uwb_msg_builder builder;

	uint16_t status_payload_size = payload_size(1, 2);

	aliro_uwb_msg_alloc(&builder, status_payload_size);
	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_NOTIFICATION,
				 ALIRO_UWB_MESSAGE_NOTIFICATION_READER_STATUS_AP,
				 status_payload_size);

	aliro_uwb_msg_add_16bit_attribute(&builder, 0, (caps << 8 | status));

	return builder.message;
}
