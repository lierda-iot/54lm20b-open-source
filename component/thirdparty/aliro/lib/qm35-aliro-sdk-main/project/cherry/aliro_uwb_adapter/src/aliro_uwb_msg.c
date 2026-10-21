/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "aliro_uwb_msg.h"

#include "aliro_log.h"
#include "aliro_uwb_msg_builder.h"
#include "aliro_uwb_msg_parser.h"

#include <aliro_uwb_adapter/aliro_uwb_adapter.h>
#include <inttypes.h>
#include <qmalloc.h>

#ifdef ALIRO_VENDOR1_EXTENSION
#include "aliro_uwb_vendor1_private.h"

extern enum aliro_uwb_err aliro_uwb_vendor1_add_to_m1(const struct aliro_uwb_session *session,
						      struct aliro_uwb_msg_builder *builder);

extern enum aliro_uwb_err aliro_uwb_vendor1_handle_attr(struct aliro_uwb_session *session,
							const struct aliro_uwb_msg_attribute *attr);
#endif

#define ALIRO_NUMBER_SLOTS_PER_ROUND_DEFAULT 12
#define ALIRO_CHANNEL_BITMASK_5 0x01
#define ALIRO_CHANNEL_BITMASK_9 0x02
#define ALIRO_MESSAGE_SETUP_M2_MASK                                     \
	(1 << ALIRO_UWB_RANGING_SERVICE_ATTR_CONFIGURATION_IDENTIFIER | \
	 1 << ALIRO_UWB_RANGING_SERVICE_ATTR_PULSE_SHAPE_COMBO |        \
	 1 << ALIRO_UWB_RANGING_SERVICE_ATTR_CHANNEL_BITMASK |          \
	 1 << ALIRO_UWB_RANGING_SERVICE_ATTR_SYNC_CODE_INDEX_BITMASK |  \
	 1 << ALIRO_UWB_RANGING_SERVICE_ATTR_RAN_MULTIPLIER |           \
	 1 << ALIRO_UWB_RANGING_SERVICE_ATTR_SLOT_BITMASK |             \
	 1 << ALIRO_UWB_RANGING_SERVICE_ATTR_HOPPING_CONFIGURATION_BITMASK)

#define ALIRO_MESSAGE_SETUP_M2_VENDOR_MASK \
	(ALIRO_MESSAGE_SETUP_M2_MASK | 1 << ALIRO_UWB_RANGING_SERVICE_ATTR_VENDOR_SPECIFIC)
#define ALIRO_MESSAGE_SETUP_M4_MASK                         \
	(1 << ALIRO_UWB_RANGING_SERVICE_ATTR_STS_INDEX0 |   \
	 1 << ALIRO_UWB_RANGING_SERVICE_ATTR_UWB_TIME0 |    \
	 1 << ALIRO_UWB_RANGING_SERVICE_ATTR_HOP_MODE_KEY | \
	 1 << ALIRO_UWB_RANGING_SERVICE_ATTR_SYNC_CODE_INDEX)

#define ALIRO_MESSAGE_SETUP_M4_VENDOR_MASK \
	(ALIRO_MESSAGE_SETUP_M4_MASK | 1 << ALIRO_UWB_RANGING_SERVICE_ATTR_VENDOR_SPECIFIC)
#define ALIRO_UWB_MESSAGE_SUSPEND_REQUEST_MASK \
	(1 << ALIRO_UWB_RANGING_SERVICE_ATTR_SESSION_IDENTIFIER)
#define ALIRO_UWB_MESSAGE_SUSPEND_RESPONSE_MASK (1 << ALIRO_UWB_RANGING_SERVICE_ATTR_STATUS)
#define ALIRO_UWB_MESSAGE_RESUME_RESPONSE_MASK            \
	(1 << ALIRO_UWB_RANGING_SERVICE_ATTR_STS_INDEX0 | \
	 1 << ALIRO_UWB_RANGING_SERVICE_ATTR_UWB_TIME0)

void aliro_uwb_msg_free(struct aliro_uwb_message *message)
{
	if (!message)
		return;

	qfree(message);
}

static bool aliro_uwb_msg_add_vendor_attribute(
	struct aliro_uwb_msg_builder *builder,
	const uint8_t oui_cid[ALIRO_UWB_RANGING_SERVICE_ATTR_VENDOR_SPECIFIC_OUI_CID_LENGTH],
	uint8_t length, uint8_t *value)
{
	if (builder->message->len + ALIRO_ATTRIBUTE_HEADER_LENGTH + length > builder->total_length)
		return false;

	builder->message->data[builder->message->len++] =
		ALIRO_UWB_RANGING_SERVICE_ATTR_VENDOR_SPECIFIC;
	builder->message->data[builder->message->len++] =
		length + ALIRO_UWB_RANGING_SERVICE_ATTR_VENDOR_SPECIFIC_OUI_CID_LENGTH;
	memcpy(&builder->message->data[builder->message->len], oui_cid,
	       ALIRO_UWB_RANGING_SERVICE_ATTR_VENDOR_SPECIFIC_OUI_CID_LENGTH);
	builder->message->len += ALIRO_UWB_RANGING_SERVICE_ATTR_VENDOR_SPECIFIC_OUI_CID_LENGTH;
	memcpy(&builder->message->data[builder->message->len], value, length);
	builder->message->len += length;

	return true;
}

static uint8_t aliro_uwb_msg_compute_ran_mutiplier(struct aliro_uwb_session *session)
{
	return session->ccc_aliro_config.ranging_duration_ms / 96;
}

static uint8_t aliro_uwb_msg_compute_number_chaps_per_slot(struct aliro_uwb_session *session)
{
	return session->ccc_aliro_config.slot_duration / 400;
}

struct aliro_uwb_message *aliro_uwb_msg_build_m1(struct aliro_uwb_session *session)
{
	struct aliro_uwb_msg_builder builder;
	uint16_t payload_length;
	uint8_t nb_attr;
	bool ret;
	struct cherry_ccc_capabilities *caps = &session->aliro_ctx->ccc_caps;
	/* Vendor data. */
	uint8_t oui_cid[3] = { 0x01, 0x02, 0x03 };
	uint8_t vendor_length = 0;
	uint8_t *vendor_data = NULL;

	nb_attr = vendor_length ? 5 : 4;

	payload_length = caps->uwb_configs.len *
				 ALIRO_UWB_RANGING_SERVICE_ATTR_CONFIGURATION_IDENTIFIER_LENGTH +
			 caps->pulse_shape_combos.len *
				 ALIRO_UWB_RANGING_SERVICE_ATTR_PULSE_SHAPE_COMBO_LENGTH +
			 ALIRO_UWB_RANGING_SERVICE_ATTR_CHANNEL_BITMASK_LENTGH +
			 ALIRO_UWB_RANGING_SERVICE_ATTR_SESSION_IDENTIFIER_LENTGH +
			 nb_attr * ALIRO_ATTRIBUTE_HEADER_LENGTH;

	if (vendor_length)
		payload_length += ALIRO_UWB_RANGING_SERVICE_ATTR_VENDOR_SPECIFIC_OUI_CID_LENGTH +
				  vendor_length;

#ifdef ALIRO_VENDOR1_EXTENSION
	payload_length += VENDOR1_ADDITIONAL_M1_LEN;
#endif

	if (!aliro_uwb_msg_alloc(&builder, payload_length))
		return NULL;

	/*
	 * The Ranging Session Setup M1 Message ID is sent by the Reader to the User Device
	 * during ranging session setup exchange.
	 *
	 * The following Attribute IDs are carried in the Payload field:
	 * 1. UWB Configuration Identifier
	 * 2. Pulse Shape Combination
	 * 3. Channel Bitmask
	 * 4. UWB Session Identifier
	 * 5. Vendor Specific attribute is optionally present.
	 */

	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_UWB_RANGING_SERVICE,
				 ALIRO_UWB_MESSAGE_SETUP_M1, payload_length);

	ret = aliro_uwb_msg_add_config_ids(&builder, caps->uwb_configs.len,
					   caps->uwb_configs.items) &&
	      aliro_uwb_msg_add_pulsehape_combos(&builder, caps->pulse_shape_combos.len,
						 caps->pulse_shape_combos.items) &&
	      aliro_uwb_msg_add_channel_bitmask(&builder, caps->channel_bitmask) &&
	      aliro_uwb_msg_add_session_id(&builder, session->session_id);

#ifdef ALIRO_VENDOR1_EXTENSION
	if (ret) {
		ret = aliro_uwb_vendor1_add_to_m1(session, &builder) == ALIRO_UWB_ERR_NONE;
	}
#endif

	if (ret && vendor_length)
		ret = aliro_uwb_msg_add_vendor_attribute(&builder, oui_cid, vendor_length,
							 vendor_data);
	if (!ret) {
		aliro_uwb_msg_free(builder.message);
		return NULL;
	}

	/* Once message is consumed aliro_uwb_session_message_free() has to be called. */
	return builder.message;
}

struct aliro_uwb_message *aliro_uwb_msg_build_m3(struct aliro_uwb_session *session)
{
	struct aliro_uwb_msg_builder builder;
	uint16_t payload_length;
	uint8_t nb_attr;
	bool ret;
	struct aliro_uwb_adapter_reader_config *reader_config = session->aliro_ctx->config;
	struct cherry_ccc_capabilities *caps = &session->aliro_ctx->ccc_caps;
	uint8_t ran_multiplier;
	uint8_t number_chaps_per_slot;
	uint8_t number_responders_nodes = 1; /* Always to 1. */
	/* Vendor data. */
	uint8_t oui_cid[3] = { 0x01, 0x02, 0x03 };
	uint8_t vendor_length = 0;
	uint8_t *vendor_data = NULL;

	nb_attr = vendor_length ? 8 : 7;

	payload_length = ALIRO_UWB_RANGING_SERVICE_ATTR_RAN_MULTIPLIER_LENGTH +
			 ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_CHAPS_PER_SLOT_LENGTH +
			 ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_RESPONDERS_NODES_LENGTH +
			 ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_SLOTS_PER_ROUND_LENGTH +
			 ALIRO_UWB_RANGING_SERVICE_ATTR_SYNC_CODE_INDEX_BITMASK_LENGTH +
			 ALIRO_UWB_RANGING_SERVICE_ATTR_HOPPING_CONFIGURATION_BITMASK_LENGTH +
			 ALIRO_UWB_RANGING_SERVICE_ATTR_MAC_MODE_LENGTH +
			 nb_attr * ALIRO_ATTRIBUTE_HEADER_LENGTH;

	if (vendor_length)
		payload_length += ALIRO_UWB_RANGING_SERVICE_ATTR_VENDOR_SPECIFIC_OUI_CID_LENGTH +
				  vendor_length;

	if (!aliro_uwb_msg_alloc(&builder, payload_length))
		return NULL;

	/*
	 * The Ranging Session Setup M3 Message ID is sent by the Reader to the User Device
	 * in response to Ranging Session Setup M2 Message ID during ranging session setup
	 * exchange.
	 *
	 * The following Attribute IDs are carried in the Payload field:
	 * 1. RAN Multiplier
	 * 2. Number Chaps per Slot
	 * 3. Number Responders Nodes
	 * 4. Number Slots per Round
	 * 5. SYNC Code Index Bitmask
	 * 6. Hopping Configuration Bitmask
	 * 7. MAC Mode
	 * 8. Vendor Specific attribute is optionally present.
	 */

	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_UWB_RANGING_SERVICE,
				 ALIRO_UWB_MESSAGE_SETUP_M3, payload_length);

	/* Aliro specification and how the Aliro UWB adapter selects each of them:
	 *  - UWB_Session_Identifier: Selected by the Aliro UWB adapter at session creation.
	 *  - Session_RAN_Multiplier: Selects the largest value among the one supported by the user
	 * device, the reader's UWB capabilities, and the one set in @min_ran_multiplier.
	 *  - Number_Chaps_per_Slot: Selects the smallest value supported by both the reader and the
	 * user device.
	 *  - Selected_Hopping_Config_Bitmask: Selects the first element of
	 * @preferred_hopping_config supported by both the user device and the reader's UWB
	 * capabilities.
	 *  - Number_Slots_per_Round: Fixed to the default value (12).
	 *  - Number_Responder_Nodes: Always set to 1, as the Aliro UWB adapter supports only one
	 * responder node.
	 *  - Mac_mode: Set to the value of @mac_mode.
	 */

	ran_multiplier = aliro_uwb_msg_compute_ran_mutiplier(session);
	session->ccc_aliro_config.slot_per_rr = ALIRO_NUMBER_SLOTS_PER_ROUND_DEFAULT;
	number_chaps_per_slot = aliro_uwb_msg_compute_number_chaps_per_slot(session);

	session->ccc_aliro_config.mac_mode = reader_config->mac_mode;

	ret = aliro_uwb_msg_add_ran_multiplier(&builder, ran_multiplier) &&
	      aliro_uwb_msg_add_chaps_per_slot(&builder, number_chaps_per_slot) &&
	      aliro_uwb_msg_add_responder_nodes_count(&builder, number_responders_nodes) &&
	      aliro_uwb_msg_add_slots_per_round(&builder, session->ccc_aliro_config.slot_per_rr) &&
	      aliro_uwb_msg_add_sync_code_index_bitmask(&builder, caps->sync_code_index_bitmask) &&
	      aliro_uwb_msg_add_hopping_config_bitmask(
		      &builder, session->ccc_aliro_config.hopping_config_bitmask) &&
	      aliro_uwb_msg_add_mac_mode(&builder, reader_config->mac_mode);

	if (ret && vendor_length)
		ret = aliro_uwb_msg_add_vendor_attribute(&builder, oui_cid, vendor_length,
							 vendor_data);

	if (!ret) {
		aliro_uwb_msg_free(builder.message);
		return NULL;
	}

	/* Once message is consumed aliro_uwb_session_message_free() has to be called. */
	return builder.message;
}

struct aliro_uwb_message *
aliro_uwb_msg_build_suspend_resume_request(struct aliro_uwb_session *session, bool suspend)
{
	struct aliro_uwb_msg_builder builder;
	uint16_t payload_length;
	bool ret;

	payload_length = ALIRO_UWB_RANGING_SERVICE_ATTR_SESSION_IDENTIFIER_LENTGH +
			 ALIRO_ATTRIBUTE_HEADER_LENGTH;

	if (!aliro_uwb_msg_alloc(&builder, payload_length))
		return NULL;

	/*
	 * The Ranging Session Suspend/Resume Request Message ID is used to request
	 * suspension/resumption of an active/suspended ranging session
	 *  for a given UWB session identifier.
	 *
	 * The following Attribute IDs are carried in the Payload field:
	 * 1. UWB Session Identifier
	 */

	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_UWB_RANGING_SERVICE,
				 suspend ? ALIRO_UWB_MESSAGE_SUSPEND_REQUEST :
					   ALIRO_UWB_MESSAGE_RESUME_REQUEST,
				 payload_length);

	ret = aliro_uwb_msg_add_session_id(&builder, session->session_id);
	if (!ret) {
		aliro_uwb_msg_free(builder.message);
		return NULL;
	}

	/* Once message is consumed aliro_uwb_session_message_free() has to be called. */
	return builder.message;
}

static struct aliro_uwb_message *
aliro_uwb_msg_build_suspend_response(struct aliro_uwb_session *session, uint8_t status)
{
	struct aliro_uwb_msg_builder builder;
	uint16_t payload_length;
	bool ret;

	/* Validate status code. */
	if (status != ALIRO_UWB_RANGING_SERVICE_STATUS_ACCEPT &&
	    status != ALIRO_UWB_RANGING_SERVICE_STATUS_REJECT) {
		QLOGE("%s: Invalid status value: %u", __func__, status);
		return NULL;
	}

	payload_length =
		ALIRO_UWB_RANGING_SERVICE_ATTR_STATUS_LENGTH + ALIRO_ATTRIBUTE_HEADER_LENGTH;

	if (!aliro_uwb_msg_alloc(&builder, payload_length)) {
		QLOGE("%s: Failed to allocate message", __func__);
		return NULL;
	}

	/*
	 * The Ranging Session Resume Response Message ID is used to notify
	 * that the session resumption request has been accepted or rejected.
	 *
	 * The following Attribute IDs are carried in the Payload field:
	 * 1. Status
	 */
	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_UWB_RANGING_SERVICE,
				 ALIRO_UWB_MESSAGE_SUSPEND_RESPONSE, payload_length);

	ret = aliro_uwb_msg_add_status(&builder, status);
	if (!ret) {
		aliro_uwb_msg_free(builder.message);
		return NULL;
	}
	return builder.message;
}

struct aliro_uwb_message *aliro_uwb_msg_build_general_error(struct aliro_uwb_session *session,
							    uint8_t error_attribute_id)
{
	struct aliro_uwb_msg_builder builder;
	uint16_t payload_length;
	bool ret;

	payload_length = ALIRO_UWB_NOTIFICATION_ATTR_EVENT_GENERAL_ERROR_LENGTH +
			 ALIRO_ATTRIBUTE_HEADER_LENGTH;

	if (!aliro_uwb_msg_alloc(&builder, payload_length))
		return NULL;

	/*
	 * The Notification Event General Error Message ID is used to notify
	 * that a general error has occurred during the ranging session.
	 *
	 * One Attribute IDs can be carried at a time in the Payload field from the following list:
	 * 1. Unknown Error
	 * 2. Resource Unavailable
	 * 3. Wrong Parameters
	 * 4. URSK Unavailable
	 */

	aliro_uwb_msg_add_header(&builder, ALIRO_UWB_PROTOCOL_TYPE_NOTIFICATION,
				 ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT, payload_length);

	ret = aliro_uwb_msg_add_error(&builder, error_attribute_id);
	if (!ret) {
		aliro_uwb_msg_free(builder.message);
		return NULL;
	}

	/* Once message is consumed aliro_uwb_session_message_free() has to be called. */
	return builder.message;
}

/* Parsing. */

/*
 * These _to_str functions are only used for logging. They can be excluded from coverage
 * and may be unused when logging is disabled by configuration.
 */

// LCOV_EXCL_START
__attribute__((unused)) static const char *aliro_uwb_msg_ranging_to_str(uint8_t id)
{
	switch (id) {
	case ALIRO_UWB_RANGING_SERVICE_ATTR_CONFIGURATION_IDENTIFIER:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_CONFIGURATION_IDENTIFIER";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_PULSE_SHAPE_COMBO:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_PULSE_SHAPE_COMBO";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_SESSION_IDENTIFIER:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_SESSION_IDENTIFIER";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_CHANNEL_BITMASK:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_CHANNEL_BITMASK";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_RAN_MULTIPLIER:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_RAN_MULTIPLIER";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_SLOT_BITMASK:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_SLOT_BITMASK";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_SYNC_CODE_INDEX_BITMASK:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_SYNC_CODE_INDEX_BITMASK";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_SYNC_CODE_INDEX:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_SYNC_CODE_INDEX";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_HOPPING_CONFIGURATION_BITMASK:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_HOPPING_CONFIGURATION_BITMASK";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_CHAPS_PER_SLOT:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_CHAPS_PER_SLOT";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_RESPONDERS_NODES:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_RESPONDERS_NODES";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_SLOTS_PER_ROUND:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_SLOTS_PER_ROUND";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_STS_INDEX0:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_STS_INDEX0";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_UWB_TIME0:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_UWB_TIME0";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_HOP_MODE_KEY:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_HOP_MODE_KEY";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_MAC_MODE:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_MAC_MODE";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_VENDOR_SPECIFIC:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_VENDOR_SPECIFIC";
	case ALIRO_UWB_RANGING_SERVICE_ATTR_STATUS:
		return "ALIRO_UWB_RANGING_SERVICE_ATTR_STATUS";
	}
	return "UNKNOWN";
}

__attribute__((unused)) static const char *aliro_uwb_msg_ranging_notification_to_str(uint8_t id)
{
	switch (id) {
	case ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING:
		return "ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING";
	case ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING_RESUME:
		return "ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING_RESUME";
	case ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING_SETUP_LATER:
		return "ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING_SETUP_LATER";
	case ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING_RESUME_LATER:
		return "ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING_RESUME_LATER";
	case ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_SECURE_RANGING_FAILED:
		return "ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_SECURE_RANGING_FAILED";
	case ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_RANGING_SUSPENDED:
		return "ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_RANGING_SUSPENDED";
	}
	return "UNKNOWN";
}

__attribute__((unused)) static const char *aliro_uwb_msg_event_notification_to_str(uint8_t id)
{
	switch (id) {
	case ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_BUSY:
		return "ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_BUSY";
	case ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_GENERAL_ERROR:
		return "ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_GENERAL_ERROR";
	case ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_READER_DESCRIPTOR:
		return "ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_READER_DESCRIPTOR";
	}
	return "UNKNOWN";
}

__attribute__((unused)) static const char *aliro_uwb_msg_general_error_to_str(uint8_t id)
{
	switch (id) {
	case ALIRO_UWB_NOTIFICATION_GENERAL_ERROR_UNKNOWN:
		return "ALIRO_UWB_NOTIFICATION_GENERAL_ERROR_UNKNOWN";
	case ALIRO_UWB_NOTIFICATION_GENERAL_ERROR_RESOURCE_UNAVAILABLE:
		return "ALIRO_UWB_NOTIFICATION_GENERAL_ERROR_RESOURCE_UNAVAILABLE";
	case ALIRO_UWB_NOTIFICATION_GENERAL_ERROR_WRONG_PARAMS:
		return "ALIRO_UWB_NOTIFICATION_GENERAL_ERROR_WRONG_PARAMS";
	case ALIRO_UWB_NOTIFICATION_GENERAL_ERROR_URSK_UNAVAILABLE:
		return "ALIRO_UWB_NOTIFICATION_GENERAL_ERROR_URSK_UNAVAILABLE";
	}
	return "UNKNOWN";
}
// LCOV_EXCL_STOP

static enum aliro_uwb_err
aliro_uwb_msg_parse_configuration_identifier(struct aliro_uwb_session *session,
					     struct aliro_uwb_msg_attribute *attr)
{
	uint16_t config_id;

	if (!aliro_uwb_msg_parser_get_16bit(attr, "configuration id", &config_id)) {
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	QLOGI("\tvalue 0x%04X", config_id);

	session->ccc_aliro_config.uwb_config_id = config_id;

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err
aliro_uwb_msg_parse_pulse_shape_combo(struct aliro_uwb_session *session,
				      struct aliro_uwb_msg_attribute *attr)
{
	uint8_t pulse_shape_combo;

	if (!aliro_uwb_msg_parser_get_8bit(attr, "pulse shape combo", &pulse_shape_combo)) {
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}
	QLOGI("\tvalue 0x%02X", pulse_shape_combo);

	session->ccc_aliro_config.pulse_shape_combo = pulse_shape_combo;

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err
aliro_uwb_msg_parse_session_identifier(struct aliro_uwb_session *session,
				       struct aliro_uwb_msg_attribute *attr)
{
	uint32_t session_id;
	if (!aliro_uwb_msg_parser_get_32bit(attr, "session id", &session_id)) {
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	QLOGI("\tvalue 0x%08X", session_id);

	/* Check session id is the good one. */
	if (session_id != session->session_id) {
		QLOGE("Bad session id received: %u instead of %u", session_id, session->session_id);
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	}

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err aliro_uwb_msg_parse_channel_bitmask(struct aliro_uwb_session *session,
							      struct aliro_uwb_msg_attribute *attr)
{
	uint8_t received_bitmask;
	if (!aliro_uwb_msg_parser_get_8bit(attr, "channel bitmask", &received_bitmask)) {
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}
	QLOGI("\tvalue 0x%02X", received_bitmask);

	if (received_bitmask == ALIRO_CHANNEL_BITMASK_5)
		session->ccc_aliro_config.channel = 5;
	else if (received_bitmask == ALIRO_CHANNEL_BITMASK_9)
		session->ccc_aliro_config.channel = 9;
	else {
		QLOGE("Unsupported channel bitmask 0x%02X", received_bitmask);
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	}

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err aliro_uwb_msg_parse_ran_multiplier(struct aliro_uwb_session *session,
							     struct aliro_uwb_msg_attribute *attr)
{
	uint8_t received_ran_multiplier, selected_ran_multiplier;

	if (!aliro_uwb_msg_parser_get_8bit(attr, "ran multiplier", &received_ran_multiplier)) {
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	QLOGI("\tvalue 0x%02X", received_ran_multiplier);

	/*
	 * The RAN mulitplier allows to define the time between 2 ranging blocks:
	 *  - T_Block RAN = RAN_Multiplier × 96 ms
	 *
	 * The time range is between 96 ms (RAN mulitplier is 1) and 24480 ms (RAN
	 * multiplier is 255).
	 *
	 * Selects the largest value among the one supported by the user device,
	 * the reader's UWB capabilities, and the one set in prefered min_ran_multiplier.
	 */
	selected_ran_multiplier = received_ran_multiplier > session->aliro_ctx->min_ran_multiplier ?
					  received_ran_multiplier :
					  session->aliro_ctx->min_ran_multiplier;
	session->ccc_aliro_config.ranging_duration_ms = 96 * selected_ran_multiplier;

	QLOGI("\tRAN mutiplier is set to %u", selected_ran_multiplier);

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err aliro_uwb_msg_parse_slot_bitmask(struct aliro_uwb_session *session,
							   struct aliro_uwb_msg_attribute *attr)
{
	uint8_t chaps_per_slots_bitmask, number_chaps_per_slot;
	uint8_t idx;

	if (!aliro_uwb_msg_parser_get_8bit(attr, "chaps per slots bitmask",
					   &chaps_per_slots_bitmask)) {
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	QLOGI("\tvalue 0x%02X", chaps_per_slots_bitmask);

	/*
	 * Number_Chaps_per_Slot: Selects the smallest value supported by both
	 * the reader and the user device.
	 */
	number_chaps_per_slot = chaps_per_slots_bitmask & session->aliro_ctx->ccc_caps.slot_bitmask;
	for (idx = 0; idx < 7; idx++) {
		if ((number_chaps_per_slot >> idx & 0x1))
			break;
	}
	switch (idx) {
	case 0:
		number_chaps_per_slot = 3;
		break;
	case 1:
		number_chaps_per_slot = 4;
		break;
	case 2:
		number_chaps_per_slot = 6;
		break;
	case 3:
		number_chaps_per_slot = 8;
		break;
	case 4:
		number_chaps_per_slot = 9;
		break;
	case 5:
		number_chaps_per_slot = 12;
		break;
	case 6:
		number_chaps_per_slot = 24;
		break;
	}
	session->ccc_aliro_config.slot_duration = 400 * number_chaps_per_slot;

	QLOGI("\tNumber Chaps per slot: %u", number_chaps_per_slot);

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err
aliro_uwb_msg_parse_sync_code_index_bitmask(struct aliro_uwb_session *session,
					    struct aliro_uwb_msg_attribute *attr)
{
	uint32_t sync_code_index_bitmask;
	if (!aliro_uwb_msg_parser_get_32bit(attr, "sync code index bitmask",
					    &sync_code_index_bitmask)) {
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	QLOGI("\tvalue 0x%08X", sync_code_index_bitmask);

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err aliro_uwb_msg_parse_sync_code_index(struct aliro_uwb_session *session,
							      struct aliro_uwb_msg_attribute *attr)
{
	uint8_t sync_code_index;

	if (!aliro_uwb_msg_parser_get_8bit(attr, "sync code index", &sync_code_index)) {
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	QLOGI("\tvalue 0x%02X", sync_code_index);

	/* Store the selected value sent by the User Device. */
	session->ccc_aliro_config.sync_code_index = sync_code_index;

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err
aliro_uwb_msg_parse_hopping_configuration_bitmask(struct aliro_uwb_session *session,
						  struct aliro_uwb_msg_attribute *attr)
{
	uint8_t idx;
	uint8_t user_device_hopping_caps;
	uint8_t compatible_hopping_caps;
	const struct aliro_uwb_preferred_hopping_configs preferred_hopping_configs =
		session->aliro_ctx->config->preferred_hopping_configs;

	if (!aliro_uwb_msg_parser_get_8bit(attr, "hopping configuration bitmask",
					   &user_device_hopping_caps)) {
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	QLOGI("\tvalue 0x%02X", user_device_hopping_caps);

	compatible_hopping_caps = CCC_2_FIRA_BITMASK_FORMAT(user_device_hopping_caps) &
				  session->aliro_ctx->ccc_caps.hopping_config_bitmask;

	/* Go over the configured preferred configs in order */
	for (idx = 0; idx < preferred_hopping_configs.count; idx++) {
		const enum aliro_hopping_config current_config =
			preferred_hopping_configs.configs[idx];
		uint8_t bitmask = 0;
		switch (current_config) {
		case ALIRO_HOPPING_CONFIG_DISABLED:
			bitmask = HOPPING_MODE_2_CAPS_NO_HOPPING_BITMASK;
			break;
		case ALIRO_HOPPING_CONFIG_CONTINUOUS_DEFAULT:
			bitmask = HOPPING_MODE_2_CAPS_CONTINUOUS_DEFAULT_BITMASK;
			break;
		case ALIRO_HOPPING_CONFIG_ADAPTIVE_DEFAULT:
			bitmask = HOPPING_MODE_2_CAPS_ADAPTIVE_DEFAULT_BITMASK;
			break;
		default:
			QLOGE("Unknown preferred hopping config: 0x%02X", current_config);
		}
		/* On each preferred config, check if compatible with the received bitmask */
		if ((bitmask != 0) && ((compatible_hopping_caps & bitmask) == bitmask)) {
			QLOGD("Selected hopping config: 0x%02X", current_config);
			/* Store hopping mode to use in JUMP format to send to UWBS over UCI. */
			session->ccc_aliro_config.hopping_mode =
				(enum cherry_ccc_hopping_mode)current_config;
			/* Store the selected bitmask in CCC format to share with the User Device
			 * over BLE. */
			session->ccc_aliro_config.hopping_config_bitmask =
				FIRA_2_CCC_BITMASK_FORMAT(bitmask);
			return ALIRO_UWB_ERR_NONE;
		}
	}
	QLOGE("No compatible hopping config found between User Device and Reader");
	return ALIRO_UWB_ERR_MSG_MALFORMED;
}

static enum aliro_uwb_err aliro_uwb_msg_parse_sts_index0(struct aliro_uwb_session *session,
							 struct aliro_uwb_msg_attribute *attr)
{
	uint32_t sts_index;
	if (!aliro_uwb_msg_parser_get_32bit(attr, "sts index", &sts_index)) {
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	QLOGI("\tvalue 0x%08X", sts_index);

	/* Store the selected value sent by the User Device. */
	session->ccc_aliro_config.sts_index = sts_index;

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err aliro_uwb_msg_parse_uwb_time0(struct aliro_uwb_session *session,
							struct aliro_uwb_msg_attribute *attr)
{
	uint64_t uwb_time;

	if (!aliro_uwb_msg_parser_get_64bit(attr, "uwb time", &uwb_time)) {
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	QLOGI("\tvalue %" PRIu64, uwb_time);

	/* Store the selected value sent by the User Device. */
	session->ccc_aliro_config.uwb_time_us = uwb_time;

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err aliro_uwb_msg_parse_hop_mode_key(struct aliro_uwb_session *session,
							   struct aliro_uwb_msg_attribute *attr)
{
	uint32_t key;

	if (!aliro_uwb_msg_parser_get_32bit(attr, "hop mode key", &key)) {
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	QLOGI("\tvalue 0x%08X", key);

	/* Store the selected value sent by the User Device. */
	memcpy(session->ccc_aliro_config.hop_mode_key, &key, CHERRY_CCC_HOP_MODE_KEY_SIZE);

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err aliro_uwb_msg_parse_status(struct aliro_uwb_msg_attribute *attr,
						     uint8_t *status)
{
	if (!aliro_uwb_msg_parser_get_8bit(attr, "status", status)) {
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}
	QLOGI("\tvalue 0x%02X", *status);

	return ALIRO_UWB_ERR_NONE;
}

static inline enum aliro_uwb_err
aliro_uwb_msg_parse_session_attribute(struct aliro_uwb_msg_attribute *attr,
				      struct aliro_uwb_session *session)
{
#ifdef ALIRO_VENDOR1_EXTENSION
	if (attr->id == ALIRO_VENDOR1_ATTR_ID) {
		return aliro_uwb_vendor1_handle_attr(session, attr);
	}
#endif

	switch (attr->id) {
	case ALIRO_UWB_RANGING_SERVICE_ATTR_CONFIGURATION_IDENTIFIER:
		return aliro_uwb_msg_parse_configuration_identifier(session, attr);
	case ALIRO_UWB_RANGING_SERVICE_ATTR_PULSE_SHAPE_COMBO:
		return aliro_uwb_msg_parse_pulse_shape_combo(session, attr);
	case ALIRO_UWB_RANGING_SERVICE_ATTR_SESSION_IDENTIFIER:
		return aliro_uwb_msg_parse_session_identifier(session, attr);
	case ALIRO_UWB_RANGING_SERVICE_ATTR_CHANNEL_BITMASK:
		return aliro_uwb_msg_parse_channel_bitmask(session, attr);
	case ALIRO_UWB_RANGING_SERVICE_ATTR_RAN_MULTIPLIER:
		return aliro_uwb_msg_parse_ran_multiplier(session, attr);
	case ALIRO_UWB_RANGING_SERVICE_ATTR_SLOT_BITMASK:
		return aliro_uwb_msg_parse_slot_bitmask(session, attr);
	case ALIRO_UWB_RANGING_SERVICE_ATTR_SYNC_CODE_INDEX_BITMASK:
		return aliro_uwb_msg_parse_sync_code_index_bitmask(session, attr);
	case ALIRO_UWB_RANGING_SERVICE_ATTR_SYNC_CODE_INDEX:
		return aliro_uwb_msg_parse_sync_code_index(session, attr);
	case ALIRO_UWB_RANGING_SERVICE_ATTR_HOPPING_CONFIGURATION_BITMASK:
		return aliro_uwb_msg_parse_hopping_configuration_bitmask(session, attr);
	case ALIRO_UWB_RANGING_SERVICE_ATTR_STS_INDEX0:
		return aliro_uwb_msg_parse_sts_index0(session, attr);
	case ALIRO_UWB_RANGING_SERVICE_ATTR_UWB_TIME0:
		return aliro_uwb_msg_parse_uwb_time0(session, attr);
	case ALIRO_UWB_RANGING_SERVICE_ATTR_HOP_MODE_KEY:
		return aliro_uwb_msg_parse_hop_mode_key(session, attr);
	case ALIRO_UWB_RANGING_SERVICE_ATTR_VENDOR_SPECIFIC:
		/* Vendor specific is not an unknown attribute but it is not
		used for now. */
		return ALIRO_UWB_ERR_NONE;
	default:
		QLOGW("Unknown attribute received: %d", attr->id);
		return ALIRO_UWB_ERR_NONE;
	}
}

static enum aliro_uwb_err aliro_uwb_msg_parse_ranging(struct aliro_uwb_session *session,
						      struct aliro_uwb_message *message,
						      uint32_t *received_attributes_mask,
						      uint8_t *status)
{
	enum aliro_uwb_err err;
	struct aliro_uwb_msg_attribute *attr = NULL;
	struct aliro_uwb_msg_parser parser = ALIRO_UWB_MSG_PARSER_INITIALIZER(message);

	*status = ALIRO_UWB_RANGING_SERVICE_STATUS_UNKNOWN;
	err = ALIRO_UWB_ERR_NONE;

	while ((attr = aliro_uwb_msg_get_attribute(&parser))) {
		QLOGI("Received ranging message attribute: %s",
		      aliro_uwb_msg_ranging_to_str(attr->id));

		if (attr->id < ALIRO_UWB_RANGING_SERVICE_ATTR_MAX)
			*received_attributes_mask |= 1 << attr->id;

		/*
		 * Special case for status attribute. It does not need to do
		 * anything at session level, just read it and set it in the
		 * out status parameter.
		 */
		if (attr->id == ALIRO_UWB_RANGING_SERVICE_ATTR_STATUS) {
			err = aliro_uwb_msg_parse_status(attr, status);
		} else {
			err = aliro_uwb_msg_parse_session_attribute(attr, session);
		}

		if (err != ALIRO_UWB_ERR_NONE) {
			return err;
		}
	}
	return ALIRO_UWB_ERR_NONE;
}

uint8_t aliro_uwb_msg_get_protocol_header(uint8_t *bytestream)
{
	return bytestream[0];
}

uint8_t aliro_uwb_msg_get_message_id(uint8_t *bytestream)
{
	return bytestream[1];
}

uint16_t aliro_uwb_msg_get_payload_length(uint8_t *bytestream)
{
	return (((bytestream[2] << 8) & 0xff00) | (bytestream[3] & 0x00ff));
}

static void compute_initiation_time(struct aliro_uwb_session *session)
{
	/**
	 * If a time offset has not been set for the session it means that time synchronization
	 * between the Reader and User Device has not been performed so uwb_time_us can't be used
	 * as-is. Instead use uwb_time_us = 0 to start the session as soon as possible.
	 */
	struct cherry_ccc_aliro_session_config *config = &session->ccc_aliro_config;

	if (session->time_offset == 0) {
		QLOGD("Time offset is 0, setting initiation time to 0");
		config->uwb_time_us = 0;
	} else {
		config->uwb_time_us += session->time_offset;
	}
}

static enum aliro_uwb_err aliro_uwb_msg_set_resume_params(const struct aliro_uwb_session *session)
{
	enum cherry_err err;
	struct cherry_ccc_aliro_session_config config = session->ccc_aliro_config;

	err = cherry_ccc_session_set_sts_index(session->ccc_session, config.sts_index);
	if (err != CHERRY_ERR_NONE) {
		QLOGE("Failed to add STS index to set_app_config_cmd: %u", err);
		return ALIRO_UWB_ERR_INTERNAL;
	}

	err = cherry_ccc_session_set_initiation_time(session->ccc_session, config.uwb_time_us);
	if (err != CHERRY_ERR_NONE) {
		QLOGE("Failed to add initiation time to set_app_config_cmd: %u", err);
		return ALIRO_UWB_ERR_INTERNAL;
	}

	return ALIRO_UWB_ERR_NONE;
}

static inline enum aliro_uwb_err aliro_uwb_msg_handle_m2(struct aliro_uwb_session *session,
							 struct aliro_uwb_message *message)
{
	enum aliro_uwb_err err;
	uint8_t status;
	struct aliro_uwb_message *m3_message;
	uint32_t received_attributes_mask = 0;

	QLOGI("ALIRO_UWB_MESSAGE_SETUP_M2 received");

	/*
	 * The Ranging Session Setup M2 Message ID is sent by the User Device to the Reader
	 * in response to Ranging Session Setup M1 Message ID during ranging session setup
	 * exchange.
	 *
	 * The following Attribute IDs are carried in the Payload field:
	 * 1. UWB Configuration Identifier
	 * 2. Pulse Shape Combination
	 * 3. Channel Bitmask
	 * 4. SYNC Code Index Bitmask
	 * 5. RAN Multiplier
	 * 6. Slot Bitmask
	 * 7. Hopping Configuration Bitmask
	 * 8. Vendor Specific attribute is optionally present.
	 */
	err = aliro_uwb_msg_parse_ranging(session, message, &received_attributes_mask, &status);
	if (err != ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to parse M2 message: %u", err);
		return err;
	}

	if (received_attributes_mask != ALIRO_MESSAGE_SETUP_M2_MASK &&
	    received_attributes_mask != ALIRO_MESSAGE_SETUP_M2_VENDOR_MASK) {
		QLOGE("Miss some attribute in Setup M2 message.");
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	if (session->state != M1_SENT) {
		QLOGE("Invalid state session state for M2 message: %u", session->state);
		return ALIRO_UWB_ERR_INVALID_STATE;
	}

	m3_message = aliro_uwb_msg_build_m3(session);
	if (!m3_message) {
		QLOGE("Failed to build M3 message.");
		return ALIRO_UWB_ERR_INTERNAL;
	}

	session->transmit(m3_message, session, session->user_data, true);
	session->state = M3_SENT;

	return ALIRO_UWB_ERR_NONE;
}

static inline enum aliro_uwb_err aliro_uwb_msg_handle_m4(struct aliro_uwb_session *session,
							 struct aliro_uwb_message *message)
{
	enum aliro_uwb_err err;
	uint8_t status;
	uint32_t received_attributes_mask = 0;

	QLOGI("ALIRO_UWB_MESSAGE_SETUP_M4 received");

	/*
	 * The Ranging Session Setup M4 Message ID is sent by the User Device to the Reader
	 * in response to a Ranging Session Setup M3 Message ID during ranging session setup
	 * exchange.
	 *
	 * The following Attribute IDs are carried in the Payload field:
	 * 1. STS Index0
	 * 2. UWB Time0
	 * 3. HOP Mode Key
	 * 4. SYNC Code Index
	 * 5. Vendor Specific attribute is optionally present.
	 */
	err = aliro_uwb_msg_parse_ranging(session, message, &received_attributes_mask, &status);
	if (err != ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to parse M4 message: %u", err);
		return err;
	}

	if (received_attributes_mask != ALIRO_MESSAGE_SETUP_M4_MASK &&
	    received_attributes_mask != ALIRO_MESSAGE_SETUP_M4_VENDOR_MASK) {
		QLOGE("Miss some attribute in Setup M4 message.");
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	if (session->state != M3_SENT) {
		QLOGE("Invalid state session state for M4 message: %u", session->state);
		return ALIRO_UWB_ERR_INVALID_STATE;
	}

	compute_initiation_time(session);

	err = aliro_uwb_session_init(session);
	if (err != ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to initialize session: %u", err);
		return err;
	}

	/* aliro_uwb_session_init ends up starting the session. */
	session->state = RANGING;

	return ALIRO_UWB_ERR_NONE;
}

static inline enum aliro_uwb_err
aliro_uwb_msg_handle_suspend_request(struct aliro_uwb_session *session,
				     struct aliro_uwb_message *message)
{
	enum aliro_uwb_err err;
	struct aliro_uwb_message *suspend_response;
	uint8_t status;
	uint32_t received_attributes_mask = 0;

	/*
	 * The Ranging Session Suspend Request Message ID is used to request suspension of
	 * an active ranging session for a given UWB session identifier.
	 *
	 * The following Attribute IDs are carried in the Payload field:
	 * 1. UWB Session Identifier
	 */
	err = aliro_uwb_msg_parse_ranging(session, message, &received_attributes_mask, &status);
	if (err != ALIRO_UWB_ERR_NONE) {
		QLOGE("aliro_uwb_msg_parse_ranging failed with err %u", err);
		return err;
	}

	/* Validate message attributes. */
	if (received_attributes_mask != ALIRO_UWB_MESSAGE_SUSPEND_REQUEST_MASK) {
		QLOGE("Miss some attribute in Suspend Request message.");
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	if (session->state != RANGING) {
		QLOGE("Invalid session state for Suspend Request message: %u", session->state);
		return ALIRO_UWB_ERR_INVALID_STATE;
	}

	err = aliro_uwb_session_stop(session);

	if (err == ALIRO_UWB_ERR_NONE) {
		status = ALIRO_UWB_RANGING_SERVICE_STATUS_ACCEPT;
	} else {
		status = ALIRO_UWB_RANGING_SERVICE_STATUS_REJECT;
	}

	suspend_response = aliro_uwb_msg_build_suspend_response(session, status);
	if (!suspend_response) {
		QLOGE("Failed to create suspend response message.");
		return ALIRO_UWB_ERR_INTERNAL;
	}

	session->transmit(suspend_response, session, session->user_data, false);
	return ALIRO_UWB_ERR_NONE;
}

static inline enum aliro_uwb_err
aliro_uwb_msg_handle_suspend_response(struct aliro_uwb_session *session,
				      struct aliro_uwb_message *message)
{
	enum aliro_uwb_err err;
	uint8_t status;
	uint32_t received_attributes_mask = 0;

	/*
	 * This Ranging Session Suspend Response Message ID is a response to Ranging
	 * Session Suspend Request Message ID.
	 *
	 * The following Attribute ID is carried in the Payload field:
	 * 1. Status
	 */
	err = aliro_uwb_msg_parse_ranging(session, message, &received_attributes_mask, &status);

	if (err != ALIRO_UWB_ERR_NONE) {
		QLOGE("aliro_uwb_msg_parse_ranging failed with err %u", err);
		return err;
	}

	if (received_attributes_mask != ALIRO_UWB_MESSAGE_SUSPEND_RESPONSE_MASK) {
		QLOGE("Miss some attribute in Suspend Response message.");
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	if (session->state != SUSPEND_REQ_SENT) {
		QLOGE("Invalid session state for Suspend Response message: %u", session->state);
		return ALIRO_UWB_ERR_INVALID_STATE;
	}

	if (status != ALIRO_UWB_RANGING_SERVICE_STATUS_ACCEPT) {
		/* User Device has not accepted the suspend request, session is still active */
		session->state = RANGING;
		return ALIRO_UWB_ERR_NONE;
	}

	/* User device has accepted the suspend request */
	return aliro_uwb_session_stop(session);
}

static inline enum aliro_uwb_err
aliro_uwb_msg_handle_resume_response(struct aliro_uwb_session *session,
				     struct aliro_uwb_message *message)
{
	enum aliro_uwb_err err;
	uint8_t status;
	uint32_t received_attributes_mask = 0;

	/*
	 * The Ranging Session Resume Response Message ID is a response to Ranging Session
	 * Resume Request Message ID.
	 *
	 * The following Attribute IDs are carried in the Payload field:
	 * 1. STS Index0
	 * 2. UWB Time0
	 */
	err = aliro_uwb_msg_parse_ranging(session, message, &received_attributes_mask, &status);
	if (err != ALIRO_UWB_ERR_NONE) {
		QLOGE("aliro_uwb_msg_parse_ranging failed with err %u", err);
		return err;
	}

	if (received_attributes_mask != ALIRO_UWB_MESSAGE_RESUME_RESPONSE_MASK) {
		QLOGE("Miss some attribute in Resume Response message.");
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	if (session->state != RESUME_REQ_SENT) {
		QLOGE("Invalid session state for Resume Response message: %u", session->state);
		return ALIRO_UWB_ERR_INVALID_STATE;
	}

	QLOGI("Resume the session");
	compute_initiation_time(session);
	err = aliro_uwb_msg_set_resume_params(session);
	if (err != ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to set resume parameters: %u", err);
		return err;
	}

	err = aliro_uwb_session_start(session);

	if (err != ALIRO_UWB_ERR_NONE) {
		return err;
	}

	session->state = RANGING;
	return ALIRO_UWB_ERR_NONE;
}

static inline enum aliro_uwb_err
aliro_uwb_msg_handle_resume_later(struct aliro_uwb_session *session)
{
	if (session->state != RESUME_REQ_SENT) {
		QLOGE("Invalid session state for Resume Later message: %u", session->state);
		return ALIRO_UWB_ERR_INVALID_STATE;
	}

	/* User Device has rejected the resume request, session is still suspended */
	session->state = SUSPENDED;
	return ALIRO_UWB_ERR_NONE;
}

static inline enum aliro_uwb_err
aliro_uwb_msg_handle_ranging_suspended(struct aliro_uwb_session *session)
{
	if (session->state != RANGING) {
		QLOGE("Invalid session state for Ranging Session Suspended notification: %u",
		      session->state);
		return ALIRO_UWB_ERR_INVALID_STATE;
	}

	/* User Device is notifying reader that it has suspended the session on its side,
	suspend it on the Reader */
	return aliro_uwb_session_stop(session);
}

static inline enum aliro_uwb_err
aliro_uwb_msg_handle_init_ranging_session_later(struct aliro_uwb_session *session)
{
	if (session->state != M1_SENT) {
		QLOGE("Invalid session state for Init Ranging Session Later message: %u",
		      session->state);
		return ALIRO_UWB_ERR_INVALID_STATE;
	}

	/* User Device has reject the session initialization after receving M1, session
	must be initialized again */
	session->state = CREATED;

	return ALIRO_UWB_ERR_NONE;
}

enum aliro_uwb_err aliro_uwb_msg_process_ranging(struct aliro_uwb_session *session,
						 struct aliro_uwb_message *message)
{
	uint8_t message_id;

	if (!session || !message) {
		QLOGE("%s: Invalid parameters - null pointers", __func__);
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	}

	message_id = aliro_uwb_msg_get_message_id(message->data);

	switch (message_id) {
	case ALIRO_UWB_MESSAGE_SETUP_M2:
		return aliro_uwb_msg_handle_m2(session, message);
	case ALIRO_UWB_MESSAGE_SETUP_M4:
		return aliro_uwb_msg_handle_m4(session, message);
	case ALIRO_UWB_MESSAGE_SUSPEND_REQUEST:
		return aliro_uwb_msg_handle_suspend_request(session, message);
	case ALIRO_UWB_MESSAGE_SUSPEND_RESPONSE:
		return aliro_uwb_msg_handle_suspend_response(session, message);
	case ALIRO_UWB_MESSAGE_RESUME_RESPONSE:
		return aliro_uwb_msg_handle_resume_response(session, message);
	default:
		QLOGI("%s: UWB Ranging Service Message [%u] not supported.", __func__, message_id);
		return ALIRO_UWB_ERR_MESSAGE_UNSUPPORTED;
	}
}

static enum aliro_uwb_err aliro_uwb_msg_handle_init(struct aliro_uwb_session *session)
{
	enum aliro_uwb_err err;

	err = aliro_uwb_session_init_setup(session);
	if (err != ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to initialize session setup: %u", err);
		return err;
	}

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err aliro_uwb_msg_parse_event_notification(struct aliro_uwb_session *session,
								 struct aliro_uwb_message *message)
{
	enum aliro_uwb_err err;
	struct aliro_uwb_msg_attribute *attr = NULL;
	struct aliro_uwb_msg_parser parser = ALIRO_UWB_MSG_PARSER_INITIALIZER(message);

	err = ALIRO_UWB_ERR_NONE;
	do {
		attr = aliro_uwb_msg_get_attribute(&parser);

		if (!attr)
			break;

		QLOGI("Received event notification message attribute: %s",
		      aliro_uwb_msg_event_notification_to_str(attr->id));

		switch (attr->id) {
		case ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_BUSY:
			QLOGI("Received BUSY event");
			/* should reset timer */
			break;
		case ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_GENERAL_ERROR:
			if (attr->length == 1) {
				QLOGI("Received error %s",
				      aliro_uwb_msg_general_error_to_str(attr->value[0]));
			} else {
				QLOGE("malformed general error message");
				err = ALIRO_UWB_ERR_MSG_MALFORMED;
			}
			/* should change the state*/
			break;
		case ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_READER_DESCRIPTOR:
			QLOGI("received reader description");
			for (int i = 0; i < attr->length; i++) {
				QLOGI("%d", attr->value[i]);
			}

			break;
		default:
			/* Ignore unknown ID. */
			break;
		}
		if (err != ALIRO_UWB_ERR_NONE)
			return err;
	} while (true);

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err
aliro_uwb_msg_parse_event_reader_status_notification(struct aliro_uwb_session *session,
						     struct aliro_uwb_message *message)
{
	enum aliro_uwb_err err;
	struct aliro_uwb_msg_attribute *attr = NULL;
	struct aliro_uwb_msg_parser parser = ALIRO_UWB_MSG_PARSER_INITIALIZER(message);

	err = ALIRO_UWB_ERR_NONE;
	do {
		attr = aliro_uwb_msg_get_attribute(&parser);

		if (!attr)
			break;

		switch (attr->id) {
		case 0: /*state*/
			QLOGI("Received new reader state event");
			if (attr->length == 2) {
				QLOGI("operation source is %d", attr->value[0]);
				QLOGI("reader status is %d", attr->value[1]);
			} else {
				QLOGE("malformed reader state message");
				err = ALIRO_UWB_ERR_MSG_MALFORMED;
			}
			break;
		default:
			/* Ignore unknown ID. */
			break;
		}
		if (err != ALIRO_UWB_ERR_NONE)
			return err;
	} while (true);

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err
aliro_uwb_msg_parse_event_reader_status_ap_completed(struct aliro_uwb_session *session,
						     struct aliro_uwb_message *message)
{
	enum aliro_uwb_err err;
	struct aliro_uwb_msg_attribute *attr = NULL;
	struct aliro_uwb_msg_parser parser = ALIRO_UWB_MSG_PARSER_INITIALIZER(message);

	err = ALIRO_UWB_ERR_NONE;
	do {
		attr = aliro_uwb_msg_get_attribute(&parser);

		if (!attr)
			break;

		switch (attr->id) {
		case 0: /*reader information*/
			if (attr->length == 2) {
				QLOGI("Received reader information for completed AP");
				/* TODO: Handle the session accordingly when AP is completed. */
			}
			break;
		default:
			/* Ignore unknown ID. */
			break;
		}
		if (err != ALIRO_UWB_ERR_NONE)
			return err;
	} while (true);

	return ALIRO_UWB_ERR_NONE;
}

static enum aliro_uwb_err
aliro_uwb_msg_parse_ranging_notification(struct aliro_uwb_session *session,
					 struct aliro_uwb_message *message)
{
	enum aliro_uwb_err err;
	struct aliro_uwb_msg_attribute *attr = NULL;
	struct aliro_uwb_msg_parser parser = ALIRO_UWB_MSG_PARSER_INITIALIZER(message);

	err = ALIRO_UWB_ERR_NONE;
	do {
		attr = aliro_uwb_msg_get_attribute(&parser);

		if (!attr)
			break;

		QLOGI("Received ranging notification message attribute: %s",
		      aliro_uwb_msg_ranging_notification_to_str(attr->id));

		switch (attr->id) {
		case ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING:
			err = aliro_uwb_msg_handle_init(session);
			break;
		case ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING_RESUME:
			err = aliro_uwb_session_resume(session);
			break;
		case ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING_SETUP_LATER:
			err = aliro_uwb_msg_handle_init_ranging_session_later(session);
			break;
		case ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_INIT_RANGING_RESUME_LATER:
			err = aliro_uwb_msg_handle_resume_later(session);
			break;
		case ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_RANGING_SUSPENDED:
			err = aliro_uwb_msg_handle_ranging_suspended(session);
			break;
		case ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING_ATTR_SECURE_RANGING_FAILED:
			break;
		default:
			/* Ignore unknown ID. */
			break;
		}
		if (err != ALIRO_UWB_ERR_NONE)
			return err;
	} while (true);

	return ALIRO_UWB_ERR_NONE;
}

enum aliro_uwb_err aliro_uwb_msg_process_notification(struct aliro_uwb_session *session,
						      struct aliro_uwb_message *message)
{
	enum aliro_uwb_err err;
	uint8_t message_id;
	message_id = aliro_uwb_msg_get_message_id(message->data);

	switch (message_id) {
	case ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT:
		err = aliro_uwb_msg_parse_event_notification(session, message);
		if (err != ALIRO_UWB_ERR_NONE) {
			QLOGE("aliro_uwb_msg_parse_event failed with err %u", err);
			return err;
		}
		break;
	case ALIRO_UWB_MESSAGE_NOTIFICATION_RANGING:
		err = aliro_uwb_msg_parse_ranging_notification(session, message);
		if (err != ALIRO_UWB_ERR_NONE) {
			QLOGE("aliro_uwb_msg_parse_ranging failed with err %u", err);
			return err;
		}
		break;
	case ALIRO_UWB_MESSAGE_NOTIFICATION_READER_STATUS_CHANGED:
		err = aliro_uwb_msg_parse_event_reader_status_notification(session, message);
		if (err != ALIRO_UWB_ERR_NONE) {
			QLOGE("aliro_uwb_msg_parse_reader_status_notification failed with err %u",
			      err);
			return err;
		}
		break;
	case ALIRO_UWB_MESSAGE_NOTIFICATION_READER_STATUS_AP:
		err = aliro_uwb_msg_parse_event_reader_status_ap_completed(session, message);
		if (err != ALIRO_UWB_ERR_NONE) {
			QLOGE("aliro_uwb_msg_parse_reader_status_ap_completed failed with err %u",
			      err);
			return err;
		}
		break;
	default:
		QLOGI("Aliro UWB notification message type %u not supported.", message_id);
		break;
	}

	return ALIRO_UWB_ERR_NONE;
}
