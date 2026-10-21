/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "aliro_uwb_msg_parser.h"

#include "aliro_log.h"

#include <stdbool.h>

struct aliro_uwb_msg_attribute *aliro_uwb_msg_get_attribute(struct aliro_uwb_msg_parser *parser)
{
	struct aliro_uwb_msg_attribute *attr;

	/* Reached the end of the message, nothing to read. */
	if (parser->offset == parser->length)
		return NULL;

	/* Read the current attribute into attr. */
	attr = (struct aliro_uwb_msg_attribute *)&parser->data[parser->offset];

	/* Advance the offset to the end the current attribute. */
	parser->offset += attr->length + ALIRO_ATTRIBUTE_HEADER_LENGTH;

	/* If this was the last attribute offset is now greater than length
	since we increase offset by ALIRO_ATTRIBUTE_HEADER_LENGTH, reset it to end
	of parser. */
	if (parser->offset > parser->length) {
		parser->offset = parser->length;
		return NULL;
	}

	return attr;
}

static inline void read_8bit(const uint8_t *data, void *out)
{
	*(uint8_t *)out = data[0];
}

static inline void read_16bit(const uint8_t *data, void *out)
{
	*(uint16_t *)out = (uint16_t)(((uint16_t)data[0] << 8) | ((uint16_t)data[1]));
}

static inline void read_32bit(const uint8_t *data, void *out)
{
	*(uint32_t *)out = ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) |
			   ((uint32_t)data[2] << 8) | ((uint32_t)data[3]);
}

static inline void read_64bit(const uint8_t *data, void *out)
{
	*(uint64_t *)out = ((uint64_t)data[0] << 56) | ((uint64_t)data[1] << 48) |
			   ((uint64_t)data[2] << 40) | ((uint64_t)data[3] << 32) |
			   ((uint64_t)data[4] << 24) | ((uint64_t)data[5] << 16) |
			   ((uint64_t)data[6] << 8) | ((uint64_t)data[7]);
}

static inline bool aliro_uwb_msg_parser_get(const struct aliro_uwb_msg_attribute *attr,
					    const char *attr_name, size_t expected_len,
					    void (*read_func)(const uint8_t *, void *out),
					    void *out)
{
	if (attr->length != expected_len) {
		QLOGE("Attribute %s length mismatch, expected %zu, got %u", attr_name, expected_len,
		      attr->length);
		return false;
	}

	read_func(attr->value, out);
	return true;
}

bool aliro_uwb_msg_parser_get_8bit(const struct aliro_uwb_msg_attribute *attr,
				   const char *attr_name, uint8_t *out)
{
	return aliro_uwb_msg_parser_get(attr, attr_name, sizeof(uint8_t), &read_8bit, out);
}

bool aliro_uwb_msg_parser_get_16bit(const struct aliro_uwb_msg_attribute *attr,
				    const char *attr_name, uint16_t *out)
{
	return aliro_uwb_msg_parser_get(attr, attr_name, sizeof(uint16_t), &read_16bit, out);
}

bool aliro_uwb_msg_parser_get_32bit(const struct aliro_uwb_msg_attribute *attr,
				    const char *attr_name, uint32_t *out)
{
	return aliro_uwb_msg_parser_get(attr, attr_name, sizeof(uint32_t), &read_32bit, out);
}

bool aliro_uwb_msg_parser_get_64bit(const struct aliro_uwb_msg_attribute *attr,
				    const char *attr_name, uint64_t *out)
{
	return aliro_uwb_msg_parser_get(attr, attr_name, sizeof(uint64_t), &read_64bit, out);
}
