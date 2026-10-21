#pragma once

/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "aliro_uwb_msg_spec.h"

#include <stdbool.h>
#include <stddef.h>

struct aliro_uwb_msg_attribute {
	/**
	 * @id: Identifier of the Attribute.
	 */
	uint8_t id;
	/**
	 * @length: Indicates length in octets of the Attribute Value field.
	 */
	uint8_t length;
	/**
	 * @value: Contains data corresponding to the Attribute ID.
	 */
	uint8_t value[];
};

struct aliro_uwb_msg_parser {
	/**
	 * @length: length of the message.
	 */
	size_t length;
	/**
	 * @offset: offset in the message.
	 */
	size_t offset;
	/**
	 * @current_data: pointer to current data in the message.
	 */
	const uint8_t *data;
};

/**
 * ALIRO_UWB_MSG_PARSER_INITIALIZER() - Initialize on stack message parser.
 * @message_: aliro uwb message.
 */
#define ALIRO_UWB_MSG_PARSER_INITIALIZER(message_)                                             \
	{                                                                                      \
		.length = message_->len, .offset = ALIRO_HEADER_LENGTH, .data = message_->data \
	}

/**
 * aliro_uwb_msg_get_attribute() - Get next attribute from message parser.
 * @parser: Pointer to message parser.
 *
 * Return: Pointer to the current attribute or NULL if no more attributes.
 */
struct aliro_uwb_msg_attribute *aliro_uwb_msg_get_attribute(struct aliro_uwb_msg_parser *parser);

/**
 * aliro_uwb_msg_parser_get_8bit() - Reads an 8-bit value from the attribute.
 * @attr: Pointer to the attribute to read from.
 * @attr_name: Name of the attribute, used for logging.
 * @out: Pointer to the output variable where the read value will be stored.
 *
 * Return: true if the value was successfully read, false otherwise.
 */
bool aliro_uwb_msg_parser_get_8bit(const struct aliro_uwb_msg_attribute *attr,
				   const char *attr_name, uint8_t *out);

/**
 * aliro_uwb_msg_parser_get_16bit() - Reads a 16-bit value from the attribute.
 * @attr: Pointer to the attribute to read from.
 * @attr_name: Name of the attribute, used for logging.
 * @out: Pointer to the output variable where the read value will be stored.
 *
 * Return: true if the value was successfully read, false otherwise.
 */
bool aliro_uwb_msg_parser_get_16bit(const struct aliro_uwb_msg_attribute *attr,
				    const char *attr_name, uint16_t *out);

/**
 * aliro_uwb_msg_parser_get_32bit() - Reads a 32-bit value from the attribute.
 * @attr: Pointer to the attribute to read from.
 * @attr_name: Name of the attribute, used for logging.
 * @out: Pointer to the output variable where the read value will be stored.
 *
 * Return: true if the value was successfully read, false otherwise.
 */
bool aliro_uwb_msg_parser_get_32bit(const struct aliro_uwb_msg_attribute *attr,
				    const char *attr_name, uint32_t *out);

/**
 * aliro_uwb_msg_parser_get_64bit() - Reads a 64-bit value from the attribute.
 * @attr: Pointer to the attribute to read from.
 * @attr_name: Name of the attribute, used for logging.
 * @out: Pointer to the output variable where the read value will be stored.
 *
 * Return: true if the value was successfully read, false otherwise.
 */
bool aliro_uwb_msg_parser_get_64bit(const struct aliro_uwb_msg_attribute *attr,
				    const char *attr_name, uint64_t *out);
