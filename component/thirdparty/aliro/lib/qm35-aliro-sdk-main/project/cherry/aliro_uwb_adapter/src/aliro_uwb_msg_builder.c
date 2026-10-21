/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "aliro_uwb_msg_builder.h"

#include <qmalloc.h>

bool aliro_uwb_msg_alloc(struct aliro_uwb_msg_builder *builder, uint16_t payload_len)
{
	builder->message =
		qmalloc(sizeof(struct aliro_uwb_message) + ALIRO_HEADER_LENGTH + payload_len);
	if (!builder->message)
		return false;
	builder->total_length = ALIRO_HEADER_LENGTH + payload_len;
	builder->message->len = 0;
	return true;
}

void aliro_uwb_msg_add_header(struct aliro_uwb_msg_builder *builder, uint8_t protocol, uint8_t id,
			      uint16_t payload_length)
{
	builder->message->data[builder->message->len++] = protocol;
	builder->message->data[builder->message->len++] = id;
	builder->message->data[builder->message->len++] = (payload_length >> 8) & 0xFF;
	builder->message->data[builder->message->len++] = payload_length & 0xFF;
}

static bool aliro_uwb_msg_add_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id,
					uint8_t length, const uint8_t *value)
{
	if (builder->message->len + ALIRO_ATTRIBUTE_HEADER_LENGTH + length >
	    builder->total_length) {
		return false;
	}

	builder->message->data[builder->message->len++] = id;
	builder->message->data[builder->message->len++] = length;

	if (length > 0 && value) {
		memcpy(&builder->message->data[builder->message->len], value, length);
		builder->message->len += length;
	}

	return true;
}

bool aliro_uwb_msg_add_empty_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id)
{
	return aliro_uwb_msg_add_attribute(builder, id, 0, NULL);
}

bool aliro_uwb_msg_add_8bit_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id,
				      uint8_t value)
{
	return aliro_uwb_msg_add_attribute(builder, id, sizeof(uint8_t), &value);
}

bool aliro_uwb_msg_add_16bit_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id,
				       uint16_t value)
{
	uint8_t buf[] = { (uint8_t)(value >> 8), (uint8_t)value };
	return aliro_uwb_msg_add_attribute(builder, id, sizeof(buf), buf);
}

bool aliro_uwb_msg_add_32bit_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id,
				       uint32_t value)
{
	uint8_t buf[] = {
		(uint8_t)(value >> 24),
		(uint8_t)(value >> 16),
		(uint8_t)(value >> 8),
		(uint8_t)value,
	};

	return aliro_uwb_msg_add_attribute(builder, id, sizeof(buf), buf);
}

bool aliro_uwb_msg_add_64bit_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id,
				       uint64_t value)
{
	uint8_t buf[] = {
		(uint8_t)(value >> 56), (uint8_t)(value >> 48), (uint8_t)(value >> 40),
		(uint8_t)(value >> 32), (uint8_t)(value >> 24), (uint8_t)(value >> 16),
		(uint8_t)(value >> 8),	(uint8_t)value,
	};

	return aliro_uwb_msg_add_attribute(builder, id, sizeof(buf), buf);
}

bool aliro_uwb_msg_add_16bit_array_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id,
					     size_t len, const uint16_t *value)
{
	uint8_t buf[2 * len];

	if (len == 0 || value == NULL) {
		return false;
	}

	for (size_t i = 0; i < len; i++) {
		buf[i * 2] = (uint8_t)(value[i] >> 8);
		buf[i * 2 + 1] = (uint8_t)value[i];
	}

	return aliro_uwb_msg_add_attribute(builder, id, sizeof(buf), buf);
}

bool aliro_uwb_msg_add_8bit_array_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id,
					    size_t len, const uint8_t *value)
{
	return aliro_uwb_msg_add_attribute(builder, id, len, value);
}

bool aliro_uwb_msg_add_config_ids(struct aliro_uwb_msg_builder *builder, size_t config_count,
				  const uint16_t *configs)
{
	return aliro_uwb_msg_add_16bit_array_attribute(
		builder, ALIRO_UWB_RANGING_SERVICE_ATTR_CONFIGURATION_IDENTIFIER, config_count,
		configs);
}

bool aliro_uwb_msg_add_pulsehape_combos(struct aliro_uwb_msg_builder *builder, size_t combo_count,
					const uint8_t *combos)
{
	return aliro_uwb_msg_add_8bit_array_attribute(
		builder, ALIRO_UWB_RANGING_SERVICE_ATTR_PULSE_SHAPE_COMBO, combo_count, combos);
}

bool aliro_uwb_msg_add_channel_bitmask(struct aliro_uwb_msg_builder *builder, uint8_t bitmask)
{
	return aliro_uwb_msg_add_8bit_attribute(
		builder, ALIRO_UWB_RANGING_SERVICE_ATTR_CHANNEL_BITMASK, bitmask);
}

bool aliro_uwb_msg_add_session_id(struct aliro_uwb_msg_builder *builder, uint32_t session_id)
{
	return aliro_uwb_msg_add_32bit_attribute(
		builder, ALIRO_UWB_RANGING_SERVICE_ATTR_SESSION_IDENTIFIER, session_id);
}

bool aliro_uwb_msg_add_ran_multiplier(struct aliro_uwb_msg_builder *builder, uint8_t ran_multiplier)
{
	return aliro_uwb_msg_add_8bit_attribute(
		builder, ALIRO_UWB_RANGING_SERVICE_ATTR_RAN_MULTIPLIER, ran_multiplier);
}

bool aliro_uwb_msg_add_chaps_per_slot(struct aliro_uwb_msg_builder *builder, uint8_t chaps_per_slot)
{
	return aliro_uwb_msg_add_8bit_attribute(
		builder, ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_CHAPS_PER_SLOT, chaps_per_slot);
}

bool aliro_uwb_msg_add_responder_nodes_count(struct aliro_uwb_msg_builder *builder,
					     uint8_t responder_nodes_count)
{
	return aliro_uwb_msg_add_8bit_attribute(
		builder, ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_RESPONDERS_NODES,
		responder_nodes_count);
}

bool aliro_uwb_msg_add_slots_per_round(struct aliro_uwb_msg_builder *builder,
				       uint8_t slots_per_round)
{
	return aliro_uwb_msg_add_8bit_attribute(
		builder, ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_SLOTS_PER_ROUND, slots_per_round);
}

bool aliro_uwb_msg_add_sync_code_index_bitmask(struct aliro_uwb_msg_builder *builder,
					       uint32_t sync_code_index_bitmask)
{
	return aliro_uwb_msg_add_32bit_attribute(
		builder, ALIRO_UWB_RANGING_SERVICE_ATTR_SYNC_CODE_INDEX_BITMASK,
		sync_code_index_bitmask);
}

bool aliro_uwb_msg_add_hopping_config_bitmask(struct aliro_uwb_msg_builder *builder,
					      uint8_t hopping_config_bitmask)
{
	return aliro_uwb_msg_add_8bit_attribute(
		builder, ALIRO_UWB_RANGING_SERVICE_ATTR_HOPPING_CONFIGURATION_BITMASK,
		hopping_config_bitmask);
}

bool aliro_uwb_msg_add_mac_mode(struct aliro_uwb_msg_builder *builder, uint8_t mac_mode)
{
	return aliro_uwb_msg_add_8bit_attribute(builder, ALIRO_UWB_RANGING_SERVICE_ATTR_MAC_MODE,
						mac_mode);
}

bool aliro_uwb_msg_add_status(struct aliro_uwb_msg_builder *builder, uint8_t status)
{
	return aliro_uwb_msg_add_8bit_attribute(builder, ALIRO_UWB_RANGING_SERVICE_ATTR_STATUS,
						status);
}

bool aliro_uwb_msg_add_error(struct aliro_uwb_msg_builder *builder, uint8_t error)
{
	return aliro_uwb_msg_add_8bit_attribute(
		builder, ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_GENERAL_ERROR, error);
}
