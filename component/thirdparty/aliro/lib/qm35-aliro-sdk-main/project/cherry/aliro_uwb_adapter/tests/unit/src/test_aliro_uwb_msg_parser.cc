/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <gmock/gmock.h>
#include <gtest/gtest.h>

extern "C" {
#include "../src/aliro_uwb_msg_parser.h"

#include <qmalloc.h>
}

#include "mock_qmalloc.hh"

static uint8_t valid_msg[4] = { /* Attribute ID */
				0x01,
				/* Attribute length */
				0X02,
				/* Attribute data */
				0x03, 0x04
};

TEST(TestAliroUwbMsgParser, empty_data_is_not_parsed)
{
	uint8_t msg[0] = {};
	struct aliro_uwb_msg_parser parser = { .length = 0, .offset = 0, .data = msg };
	EXPECT_EQ(aliro_uwb_msg_get_attribute(&parser), nullptr);
}

TEST(TestAliroUwbMsgParser, offset_eq_length_fails)
{
	struct aliro_uwb_msg_parser parser = { .length = 4, .offset = 4, .data = valid_msg };
	EXPECT_EQ(aliro_uwb_msg_get_attribute(&parser), nullptr);
}

TEST(TestAliroUwbMsgParser, offset_gt_length_fails)
{
	struct aliro_uwb_msg_parser parser = { .length = 4, .offset = 5, .data = valid_msg };
	EXPECT_EQ(aliro_uwb_msg_get_attribute(&parser), nullptr);
}

TEST(TestAliroUwbMsgParser, msg_with_length_gt_data_fails)
{
	uint8_t msg[4] = { /* Attribute ID */
			   0x01,
			   /* Attribute length, longer that actual data length */
			   0x03,
			   /* Attribute data */
			   0x03, 0x04
	};
	struct aliro_uwb_msg_parser parser = { .length = 4, .offset = 0, .data = msg };
	EXPECT_EQ(aliro_uwb_msg_get_attribute(&parser), nullptr);
}

TEST(TestAliroUwbMsgParser, well_formed_attribute_is_parsed)
{
	const size_t len = 4;

	struct aliro_uwb_msg_parser parser = { .length = len, .offset = 0, .data = valid_msg };
	struct aliro_uwb_msg_attribute *attr = aliro_uwb_msg_get_attribute(&parser);

	EXPECT_NE(attr, nullptr);
	EXPECT_EQ(attr->id, 0x01);
	EXPECT_EQ(attr->length, 0x02);
	EXPECT_EQ(attr->value[0], 0x03);
	EXPECT_EQ(attr->value[1], 0x04);

	EXPECT_EQ(parser.offset, 4);
}

class TestAliroUwbMsgAttrParser : public ::testing::Test {
    protected:
	void SetUp() override
	{
	}

	void TearDown() override
	{
		if (!attr) {
			return;
		}
		qfree(attr);
	}

    public:
	void createAttr(size_t length, uint8_t *value)
	{
		mockQmalloc.implicit_call();
		attr = (struct aliro_uwb_msg_attribute *)qmalloc(
			sizeof(struct aliro_uwb_msg_attribute) + length);
		/* ID is irrelevant for parser tests as we only look att size and value */
		attr->id = 0x01;
		attr->length = length;
		memcpy(attr->value, value, length);
	}

	struct aliro_uwb_msg_attribute *attr;
	MockQmalloc mockQmalloc;
	/* Attribute name param of parsing function is only used for logging.
	It can be hardcoded in tests */
	static constexpr const char *attr_name = "test_attr";
};

TEST_F(TestAliroUwbMsgAttrParser, well_formatted_8bit_attr_is_parsed)
{
	uint8_t value[] = { 0x02 };

	createAttr(1, value);

	uint8_t parsed;

	EXPECT_TRUE(aliro_uwb_msg_parser_get_8bit(attr, attr_name, &parsed));
	EXPECT_EQ(parsed, 0x02);
}

TEST_F(TestAliroUwbMsgAttrParser, malformed_8bit_attr_fails)
{
	uint8_t value[] = { 0x02, 0x03 };

	createAttr(2, value);

	uint8_t parsed;
	EXPECT_FALSE(aliro_uwb_msg_parser_get_8bit(attr, attr_name, &parsed));
}

TEST_F(TestAliroUwbMsgAttrParser, well_formatted_16bit_attr_is_parsed)
{
	uint8_t value[] = { 0x01, 0x02 };

	createAttr(2, value);

	uint16_t parsed;

	EXPECT_TRUE(aliro_uwb_msg_parser_get_16bit(attr, attr_name, &parsed));
	EXPECT_EQ(parsed, 0x0102);
}

TEST_F(TestAliroUwbMsgAttrParser, malformed_16bit_attr_fails)
{
	uint8_t value[] = { 0x01 };

	createAttr(1, value);

	uint16_t parsed;
	EXPECT_FALSE(aliro_uwb_msg_parser_get_16bit(attr, attr_name, &parsed));
}

TEST_F(TestAliroUwbMsgAttrParser, well_formatted_32bit_attr_is_parsed)
{
	uint8_t value[] = { 0x01, 0x02, 0x03, 0x04 };

	createAttr(4, value);

	uint32_t parsed;

	EXPECT_TRUE(aliro_uwb_msg_parser_get_32bit(attr, attr_name, &parsed));
	EXPECT_EQ(parsed, 0x01020304);
}

TEST_F(TestAliroUwbMsgAttrParser, malformed_32bit_attr_fails)
{
	uint8_t value[] = { 0x01, 0x02, 0x03 };

	createAttr(3, value);

	uint32_t parsed;
	EXPECT_FALSE(aliro_uwb_msg_parser_get_32bit(attr, attr_name, &parsed));
}

TEST_F(TestAliroUwbMsgAttrParser, well_formatted_64bit_attr_is_parsed)
{
	uint8_t value[] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08 };

	createAttr(8, value);

	uint64_t parsed;

	EXPECT_TRUE(aliro_uwb_msg_parser_get_64bit(attr, attr_name, &parsed));
	EXPECT_EQ(parsed, 0x0102030405060708);
}

TEST_F(TestAliroUwbMsgAttrParser, malformed_64bit_attr_fails)
{
	uint8_t value[] = { 0x01, 0x02, 0x03, 0x04, 0x05 };

	createAttr(5, value);

	uint64_t parsed;
	EXPECT_FALSE(aliro_uwb_msg_parser_get_64bit(attr, attr_name, &parsed));
}
