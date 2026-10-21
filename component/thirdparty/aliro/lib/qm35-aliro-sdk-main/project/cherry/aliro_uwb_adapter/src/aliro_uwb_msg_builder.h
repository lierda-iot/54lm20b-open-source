/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include "aliro_uwb_adapter_private.h"
#include "aliro_uwb_msg_spec.h"

#include <aliro_uwb_adapter/aliro_uwb_session.h>
#include <stddef.h>

struct aliro_uwb_msg_builder {
	/**
	 * @message: pointer to the message.
	 */
	struct aliro_uwb_message *message;
	/**
	 * @length: total length of the message.
	 */
	size_t total_length;
};

/**
 * aliro_uwb_msg_alloc() - Allocate a message with the given payload length.
 *
 * @builder: pointer to the message builder containing the message to allocate.
 * @payload_len: length of the payload.
 */
bool aliro_uwb_msg_alloc(struct aliro_uwb_msg_builder *builder, uint16_t payload_len);

/**
 * aliro_uwb_msg_add_header() - Adds the 4 bytes Aliro header to the message builder.
 *
 * @builder: pointer to the message builder.
 * @protocol: protocol ID.
 * @id: message ID.
 * @payload_length: payload length.
 */
void aliro_uwb_msg_add_header(struct aliro_uwb_msg_builder *builder, uint8_t protocol, uint8_t id,
			      uint16_t payload_length);

/**
 * aliro_uwb_msg_add_empty_attribute() - Adds an attribute with no value to the message builder,
 * only attribute ID and a length of 0.
 *
 * @builder: pointer to the message builder.
 * @id: attribute id.
 */
bool aliro_uwb_msg_add_empty_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id);
/**
 * aliro_uwb_msg_add_8bit_attribute() - Adds a 8 bit attribute to the message builder.
 *
 * @builder: pointer to the message builder.
 * @id: attribute id.
 * @value: attribute value.
 */
bool aliro_uwb_msg_add_8bit_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id,
				      uint8_t value);

/**
 * aliro_uwb_msg_add_16bit_attribute() - Adds a 16 bit attribute to the message builder.
 *
 * @builder: pointer to the message builder.
 * @id: attribute id.
 * @value: attribute value.
 */
bool aliro_uwb_msg_add_16bit_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id,
				       uint16_t value);

/**
 * aliro_uwb_msg_add_32bit_attribute() - Adds a 32 bit attribute to the message builder.
 *
 * @builder: pointer to the message builder.
 * @id: attribute id.
 * @value: attribute value.
 */
bool aliro_uwb_msg_add_32bit_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id,
				       uint32_t value);

/**
 * aliro_uwb_msg_add_64bit_attribute() - Adds a 64 bit attribute to the message builder.
 *
 * @builder: pointer to the message builder.
 * @id: attribute id.
 * @value: attribute value.
 */
bool aliro_uwb_msg_add_64bit_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id,
				       uint64_t value);

/**
 * aliro_uwb_msg_add_16bit_array_attribute() - Adds a 16 bit array attribute to the message builder.
 *
 * @builder: pointer to the message builder.
 * @id: attribute id.
 * @len: length of the array.
 * @value: pointer to the array of values.
 */
bool aliro_uwb_msg_add_16bit_array_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id,
					     size_t len, const uint16_t *value);

/**
 * aliro_uwb_msg_add_8bit_array_attribute() - Adds a 8 bit array attribute to the message builder.
 *
 * @builder: pointer to the message builder.
 * @id: attribute id.
 * @len: length of the array.
 * @value: pointer to the array of values.
 */
bool aliro_uwb_msg_add_8bit_array_attribute(struct aliro_uwb_msg_builder *builder, uint8_t id,
					    size_t len, const uint8_t *value);

/**
 * aliro_uwb_msg_add_config_ids() - Adds configuration IDs to the message builder.
 *
 * @builder: pointer to the message builder.
 * @config_count: number of configuration IDs.
 * @configs: pointer to the array of configuration IDs.
 */
bool aliro_uwb_msg_add_config_ids(struct aliro_uwb_msg_builder *builder, size_t config_count,
				  const uint16_t *configs);

/**
 * aliro_uwb_msg_add_pulsehape_combos() - Adds pulse shape combinations list to the message builder.
 *
 * @builder: pointer to the message builder.
 * @combo_count: number of pulse shape combinations.
 * @combos: pointer to the array of pulse shape combinations.
 */
bool aliro_uwb_msg_add_pulsehape_combos(struct aliro_uwb_msg_builder *builder, size_t combo_count,
					const uint8_t *combos);

/**
 * aliro_uwb_msg_add_channel_bitmask() - Adds channel bitmask to the message builder.
 *
 * @builder: pointer to the message builder.
 * @bitmask: channel bitmask value.
 */
bool aliro_uwb_msg_add_channel_bitmask(struct aliro_uwb_msg_builder *builder, uint8_t bitmask);

/**
 * aliro_uwb_msg_add_session_id() - Adds session ID to the message builder.
 *
 * @builder: pointer to the message builder.
 * @session_id: session ID value.
 */
bool aliro_uwb_msg_add_session_id(struct aliro_uwb_msg_builder *builder, uint32_t session_id);

/**
 * aliro_uwb_msg_add_ran_multiplier() - Adds RAN multiplier to the message builder.
 *
 * @builder: pointer to the message builder.
 * @ran_multiplier: RAN multiplier value.
 */
bool aliro_uwb_msg_add_ran_multiplier(struct aliro_uwb_msg_builder *builder,
				      uint8_t ran_multiplier);

/**
 * aliro_uwb_msg_add_chaps_per_slot() - Adds chaps per slot to the message builder.
 *
 * @builder: pointer to the message builder.
 * @chaps_per_slot: chaps per slot value.
 */
bool aliro_uwb_msg_add_chaps_per_slot(struct aliro_uwb_msg_builder *builder,
				      uint8_t chaps_per_slot);

/**
 * aliro_uwb_msg_add_responder_nodes_count() - Adds responder nodes count to the message builder.
 *
 * @builder: pointer to the message builder.
 * @responder_nodes_count: responder nodes count value.
 */
bool aliro_uwb_msg_add_responder_nodes_count(struct aliro_uwb_msg_builder *builder,
					     uint8_t responder_nodes_count);

/**
 * aliro_uwb_msg_add_slots_per_round() - Adds slots per round to the message builder.
 *
 * @builder: pointer to the message builder.
 * @slots_per_round: slots per round value.
 */
bool aliro_uwb_msg_add_slots_per_round(struct aliro_uwb_msg_builder *builder,
				       uint8_t slots_per_round);

/**
 * aliro_uwb_msg_add_sync_code_index_bitmask() - Adds sync code index bitmask to the message
 * builder.
 *
 * @builder: pointer to the message builder.
 * @sync_code_index_bitmask: sync code index bitmask value.
 */
bool aliro_uwb_msg_add_sync_code_index_bitmask(struct aliro_uwb_msg_builder *builder,
					       uint32_t sync_code_index_bitmask);

/**
 * aliro_uwb_msg_add_hopping_config_bitmask() - Adds hopping config bitmask to the message
 * builder.
 *
 * @builder: pointer to the message builder.
 * @hopping_config_bitmask: hopping config bitmask value.
 */
bool aliro_uwb_msg_add_hopping_config_bitmask(struct aliro_uwb_msg_builder *builder,
					      uint8_t hopping_config_bitmask);

/**
 * aliro_uwb_msg_add_mac_mode() - Adds MAC mode to the message builder.
 *
 * @builder: pointer to the message builder.
 * @mac_mode: MAC mode value.
 */
bool aliro_uwb_msg_add_mac_mode(struct aliro_uwb_msg_builder *builder, uint8_t mac_mode);

/**
 * aliro_uwb_msg_add_status() - Adds status to the message builder.
 *
 * @builder: pointer to the message builder.
 * @status: status value.
 */
bool aliro_uwb_msg_add_status(struct aliro_uwb_msg_builder *builder, uint8_t status);

/**
 * aliro_uwb_msg_add_error() - Adds error to the message builder.
 *
 * @builder: pointer to the message builder.
 * @error: error value.
 */
bool aliro_uwb_msg_add_error(struct aliro_uwb_msg_builder *builder, uint8_t error);
