/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "ble_messages.h"

#include <qmalloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <util_log.h>

#define DUMP_BUFFER_LEN 48

enum protocol {
	PROTOCOL_RANGING = 0x01,
	PROTOCOL_NOTIFICATION = 0x02,
};

enum ranging_msg_id {
	RANGING_MSG_ID_M2 = 0x01,
	RANGING_MSG_ID_M4 = 0x03,
	RANGING_MSG_ID_SUSPEND_REQUEST = 0x04,
	RANGING_MSG_ID_SUSPEND_RESPONSE = 0x05,
	RANGING_MSG_ID_RESUME_RESPONSE = 0x07,
};

enum notification_msg_id {
	NOTIFICATION_MSG_ID_EVENT = 0x00,
	NOTIFICATION_MSG_ID_RANGING = 0x01,
};

#define ATTR_ID_INITIATE_RANGING 0x00

static const uint8_t initiate_ranging_msg[] = {
	PROTOCOL_NOTIFICATION, NOTIFICATION_MSG_ID_RANGING, 0x00, 0x02,
	/* Initiate Ranging Session. */
	ATTR_ID_INITIATE_RANGING, 0x00
};

/* Structures for M2 and M4 messages. */
struct __attribute__((packed)) _aliro_message_m2 {
	uint8_t header[4];
	uint8_t uwb_config_id_header[2];
	uint8_t uwb_config_id[2];
	uint8_t pulse_shape_combo_header[2];
	uint8_t pulse_shape_combo;
	uint8_t channel_bitmask_header[2];
	uint8_t channel_bitmask;
	uint8_t sync_code_index_bitmask_header[2];
	uint8_t sync_code_index_bitmask[4];
	uint8_t ran_multiplier_header[2];
	uint8_t ran_multiplier;
	uint8_t slot_bitmask_header[2];
	uint8_t slot_bitmask;
	uint8_t hopping_configuration_bitmask_header[2];
	uint8_t hopping_configuration_bitmask;
};

struct __attribute__((packed)) _aliro_message_m4 {
	uint8_t header[4];
	uint8_t sts_index0_header[2];
	uint8_t sts_index0[4];
	uint8_t uwb_time0_header[2];
	uint8_t uwb_time0[8];
	uint8_t hop_mode_header[2];
	uint8_t hop_mode_key[4];
	uint8_t sync_code_index_header[2];
	uint8_t sync_code_index;
};

struct __attribute__((packed)) _aliro_message_suspend_request {
	uint8_t header[4];
	uint8_t session_id_header[2];
	uint8_t session_id[4];
};

struct __attribute__((packed)) _aliro_message_suspend_reponse {
	uint8_t header[4];
	uint8_t session_id_header[2];
	uint8_t session_id[4];
};

struct __attribute__((packed)) _aliro_message_resume_response {
	uint8_t header[4];
	uint8_t sts_index_header[2];
	uint8_t sts_index[4];
	uint8_t uwb_time0_header[2];
	uint8_t uwb_time0[8];
};

static bool is_le()
{
	uint16_t test = 0x001;
	return (*(uint8_t *)&test) == 0x1;
}

static void write_be(const void *value, size_t size, void *out)
{
	if (!is_le()) {
		memcpy(out, value, size);
		return;
	}

	for (size_t i = 0; i < size; i++) {
		((uint8_t *)out)[i] = ((uint8_t *)value)[size - 1 - i];
	}
}

void aliro_dump_message(struct aliro_uwb_message *message)
{
	uint16_t i;
	char buffer[DUMP_BUFFER_LEN + 1];
	char *dest = buffer;
	const char *max = buffer + DUMP_BUFFER_LEN;

	if (!message) {
		QLOGE("No message to dump.");
		return;
	}

	QLOGD("------------ BEGIN ALIRO MESSAGE ------------");
	for (i = 0; i < message->len; ++i) {
		dest += sprintf(dest, "%02x ", message->data[i]);
		if (dest >= max) {
			/* The line is full, flush. */
			QLOGD("Sending: %s", buffer);
			dest = buffer;
		}
	}
	if (dest != buffer) {
		/* Flush incomplete line. */
		QLOGD("Sending: %s", buffer);
	}
	QLOGD("------------ END ALIRO MESSAGE --------------");
}

struct aliro_uwb_message *build_initiate_ranging_message()
{
	const size_t len =
		sizeof(struct aliro_uwb_message) + sizeof(initiate_ranging_msg);

	struct aliro_uwb_message *message =
		(struct aliro_uwb_message *)qmalloc(len);

	if (!message) {
		QLOGE("Failed to allocate memory for initiate ranging message.");
		return NULL;
	}

	message->len = sizeof(initiate_ranging_msg);
	memcpy(message->data, initiate_ranging_msg, message->len);
	return message;
}

struct aliro_uwb_message *
build_m2(uint16_t config_id, uint8_t pulse_shape_combo, uint8_t channel_bitmask,
	 uint32_t sync_code_index_bitmask, uint8_t ran_multiplier,
	 uint8_t slot_bitmask, uint8_t hopping_config_bitmask)
{
	size_t len, m2_size;
	struct aliro_uwb_message *message;

	/* 1 byte parameters can be written directly */
	struct _aliro_message_m2 m2 = {
		.header = { PROTOCOL_RANGING, RANGING_MSG_ID_M2, 0x00, 0x19 },
		.uwb_config_id_header = { 0x00, 0x02 },
		.pulse_shape_combo_header = { 0x01, 0x01 },
		.pulse_shape_combo = pulse_shape_combo,
		.channel_bitmask_header = { 0x03, 0x01 },
		.channel_bitmask = channel_bitmask,
		.sync_code_index_bitmask_header = { 0x06, 0x04 },
		.ran_multiplier_header = { 0x04, 0x01 },
		.ran_multiplier = ran_multiplier,
		.slot_bitmask_header = { 0x05, 0x01 },
		.slot_bitmask = slot_bitmask,
		.hopping_configuration_bitmask_header = { 0x08, 0x01 },
		.hopping_configuration_bitmask = hopping_config_bitmask,
	};
	/* Multi byte parameters must be written in big endian */
	write_be(&config_id, sizeof(config_id), m2.uwb_config_id);
	write_be(&sync_code_index_bitmask, sizeof(sync_code_index_bitmask),
		 m2.sync_code_index_bitmask);
	m2_size = sizeof(m2);

	len = sizeof(struct aliro_uwb_message) + m2_size;
	message = (struct aliro_uwb_message *)qmalloc(len);

	if (!message) {
		QLOGE("Failed to allocate memory for M2 message.");
		return NULL;
	}
	message->len = m2_size;
	memcpy(&message->data, &m2, m2_size);
	return message;
}

struct aliro_uwb_message *build_m4(uint32_t sts_index0, uint64_t uwb_time0,
				   uint8_t hop_mode_key[4],
				   uint8_t sync_code_index)
{
	size_t len, m4_size;
	struct aliro_uwb_message *message;

	struct _aliro_message_m4 m4 = {
		.header = { PROTOCOL_RANGING, RANGING_MSG_ID_M4, 0x00, 0x19 },
		.sts_index0_header = { 0x0C, 0x04 },
		.uwb_time0_header = { 0x0D, 0x08 },
		.hop_mode_header = { 0x0E, 0x04 },
		.sync_code_index_header = { 0x07, 0x01 },
		.sync_code_index = sync_code_index,
	};

	write_be(&sts_index0, sizeof(sts_index0), m4.sts_index0);
	write_be(&uwb_time0, sizeof(uwb_time0), m4.uwb_time0);
	memcpy(m4.hop_mode_key, hop_mode_key, sizeof(m4.hop_mode_key));
	m4_size = sizeof(m4);

	len = sizeof(struct aliro_uwb_message) + m4_size;
	message = (struct aliro_uwb_message *)qmalloc(len);

	if (!message) {
		QLOGE("Failed to allocate memory for M4 message.");
		return NULL;
	}
	message->len = m4_size;
	memcpy(&message->data, &m4, m4_size);
	return message;
}

struct aliro_uwb_message *build_suspend_request_message(uint32_t session_id)
{
	size_t len, suspend_req_size;
	struct aliro_uwb_message *message;

	struct _aliro_message_suspend_request msg = {
		.header = { PROTOCOL_RANGING, RANGING_MSG_ID_SUSPEND_REQUEST,
			    0x00, 0x06 },
		.session_id_header = { 0x02, 0x04 },
	};
	write_be(&session_id, sizeof(session_id), msg.session_id);

	suspend_req_size = sizeof(msg);
	len = sizeof(struct aliro_uwb_message) + suspend_req_size;

	message = (struct aliro_uwb_message *)qmalloc(len);

	if (!message) {
		QLOGE("Failed to allocate memory for suspend request message.");
		return NULL;
	}
	message->len = suspend_req_size;
	memcpy(&message->data, &msg, suspend_req_size);
	return message;
}

struct aliro_uwb_message *build_suspend_response_message(uint8_t status)
{
	uint8_t suspend_response_msg[] = { PROTOCOL_RANGING,
					   RANGING_MSG_ID_SUSPEND_RESPONSE,
					   0x00,
					   0x03,
					   0x11,
					   0x01,
					   status };

	size_t len =
		sizeof(struct aliro_uwb_message) + sizeof(suspend_response_msg);
	struct aliro_uwb_message *message =
		(struct aliro_uwb_message *)qmalloc(len);

	if (!message) {
		QLOGE("Failed to allocate memory for suspend response message.");
		return NULL;
	}

	message->len = sizeof(suspend_response_msg);
	memcpy(message->data, suspend_response_msg, message->len);
	return message;
}

struct aliro_uwb_message *build_resume_response_message(uint32_t sts_index0,
							uint64_t uwb_time0)
{
	size_t len, resume_msg_size;
	struct aliro_uwb_message *message;

	struct _aliro_message_resume_response msg = {
		.header = { PROTOCOL_RANGING, RANGING_MSG_ID_RESUME_RESPONSE,
			    0x00, 0x10 },
		.sts_index_header = { 0x0C, 0x04 },
		.uwb_time0_header = { 0x0D, 0x08 },
	};

	write_be(&sts_index0, sizeof(sts_index0), msg.sts_index);
	write_be(&uwb_time0, sizeof(uwb_time0), msg.uwb_time0);

	resume_msg_size = sizeof(msg);
	len = sizeof(struct aliro_uwb_message) + resume_msg_size;

	message = (struct aliro_uwb_message *)qmalloc(len);

	if (!message) {
		QLOGE("Failed to allocate memory for resume response message.");
		return NULL;
	}

	message->len = resume_msg_size;
	memcpy(&message->data, &msg, resume_msg_size);
	return message;
}
