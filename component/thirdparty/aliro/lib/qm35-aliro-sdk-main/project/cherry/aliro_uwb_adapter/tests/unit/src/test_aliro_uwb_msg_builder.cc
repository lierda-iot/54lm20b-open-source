/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <vector>

extern "C" {
#include "../src/aliro_uwb_msg_builder.h"

#include <qmalloc.h>
}

#include "mock_qmalloc.hh"

using ::testing::ElementsAreArray;
using ::testing::Return;

TEST(TestAliroUwbMsgBuilderAlloc, alloc_fails_when_msg_qmalloc_fails)
{
	const uint16_t payload_len = 8;
	struct aliro_uwb_msg_builder builder;

	MockQmalloc qmalloc;
	EXPECT_CALL(qmalloc, qmalloc_internal).WillOnce(Return(nullptr));

	EXPECT_FALSE(aliro_uwb_msg_alloc(&builder, payload_len));
	EXPECT_EQ(nullptr, builder.message);
}

TEST(TestAliroUwbMsgBuilderAlloc, alloc_sets_total_length)
{
	const uint16_t payload_len = 8;
	struct aliro_uwb_msg_builder builder;

	MockQmalloc qmalloc;
	qmalloc.implicit_call();

	EXPECT_TRUE(aliro_uwb_msg_alloc(&builder, payload_len));
	EXPECT_NE(nullptr, builder.message);
	/* Message length must be 0 on newly allocated builder */
	EXPECT_EQ(0, builder.message->len);
	/* But total length should take payload + header length into account */
	EXPECT_EQ(payload_len + ALIRO_HEADER_LENGTH, builder.total_length);

	qfree(builder.message);
}

class TestAliroUwbMsgBuilder : public ::testing::Test {
    public:
	void TearDown()
	{
		if (builder.message) {
			qfree(builder.message);
		}
	}

	/*
	 * Create the message builder with the given payload length.
	 */
	void createBuilder(uint16_t payload_len)
	{
		qmalloc.implicit_call();
		EXPECT_TRUE(aliro_uwb_msg_alloc(&builder, payload_len));
	}

	/*
	 * Create the message building with the size of a single attribute.
	 */
	void createSingleAttrBuilder(uint16_t attr_size)
	{
		createBuilder(attr_size + ALIRO_ATTRIBUTE_HEADER_LENGTH);
	}

	/*
	 * Expect the builder's message data to equals the expected vector
	 */
	void expectMessageData(const std::vector<uint8_t> &expected)
	{
		const std::vector<uint8_t> message_data{
			builder.message->data, builder.message->data + builder.message->len
		};
		EXPECT_THAT(message_data, ElementsAreArray(expected));
	}

	/**
	 * Expect the builder's message data to have the given id/size attribute header and
	 * value content.
	 */
	void expectAttr(uint8_t id, size_t len, const std::vector<uint8_t> &value)
	{
		std::vector<uint8_t> attr_header{
			id,
			static_cast<uint8_t>(len),
		};
		attr_header.insert(attr_header.end(), value.begin(), value.end());
		expectMessageData(attr_header);
	}

	/**
	 * Specialization of the addAttributeTest helper for 8-bit attributes.
	 *
	 * Just takes in the attribute id and the write function and checks that calling
	 * the functions does write a 8 bit attribute with attr_id in the message.
	 */
	void addByteAttributeTest(uint8_t attr_id,
				  bool (*add_func)(struct aliro_uwb_msg_builder *, uint8_t))
	{
		uint8_t value = 0xAB;
		addAttributeTest<uint8_t>(value, attr_id, 1, add_func, { value });
	}

	/**
	 * Specialization of the addAttributeTest helper for 32-bit attributes.
	 *
	 * Just takes in the attribute id and the write function and checks that calling
	 * the functions does write a 32 bit attribute with attr_id in the message.
	 */
	void addIntAttributeTest(uint8_t attr_id,
				 bool (*add_func)(struct aliro_uwb_msg_builder *, uint32_t))
	{
		uint32_t value = 0x12345678;
		addAttributeTest<uint32_t>(value, attr_id, 4, add_func, { 0x12, 0x34, 0x56, 0x78 });
	}

	struct aliro_uwb_msg_builder builder;
	MockQmalloc qmalloc;

    private:
	/**
	 * Helper for single attribute add tests. This takes in the value to
	 * write, its attribute id its size and a pointer to the function to use
	 * to write this attribute as well as the expected byte array that should
	 * end up being written in the message.
	 */
	template <typename T>
	void addAttributeTest(T value, uint8_t attr_id, size_t attr_size,
			      bool (*add_func)(struct aliro_uwb_msg_builder *, T),
			      const std::vector<uint8_t> &expected_value)
	{
		/* Create the builder with enough size to write the attribute. */
		createBuilder(attr_size);
		/* Call the msg builder function to add the attribute to the message,
		 * expect it to succeed.
		 */
		EXPECT_TRUE(add_func(&builder, value));
		/* Once the value has been written, read the message and expect to find
		 * the given attribute id, length and value.
		 */
		expectAttr(attr_id, attr_size, expected_value);
	}
};

TEST_F(TestAliroUwbMsgBuilder, add_header)
{
	uint8_t protocol = 0x01;
	uint8_t message_id = 0x02;
	uint16_t payload_length = 0x0304;

	createBuilder(payload_length);

	aliro_uwb_msg_add_header(&builder, protocol, message_id, payload_length);

	EXPECT_EQ(builder.message->len,
		  sizeof(protocol) + sizeof(message_id) + sizeof(payload_length));

	const std::vector<uint8_t> expected_header = { /* Protocol */ 0x01,
						       /* Message ID */
						       0x02,
						       /* Payload Length */
						       0x03, 0x04 };

	expectMessageData(expected_header);
}

TEST_F(TestAliroUwbMsgBuilder, add_empty_attribute)
{
	createSingleAttrBuilder(0);
	EXPECT_TRUE(aliro_uwb_msg_add_empty_attribute(&builder, 0x52));
	EXPECT_EQ(builder.message->len, ALIRO_ATTRIBUTE_HEADER_LENGTH);

	const std::vector<uint8_t> expected = { /* Attribute ID */ 0x52,
						/* Length */ 0x0 };
	expectMessageData(expected);
}

TEST_F(TestAliroUwbMsgBuilder, add_8bit_attribute)
{
	size_t payload_len = 1;
	createBuilder(payload_len);
	EXPECT_TRUE(aliro_uwb_msg_add_8bit_attribute(&builder, 0xAB, 0xCD));

	EXPECT_EQ(builder.message->len, ALIRO_ATTRIBUTE_HEADER_LENGTH + payload_len);

	const std::vector<uint8_t> expected = { /* Attribute ID */ 0xAB,
						/* Length */ 0x1, /* Value*/ 0xCD };
	expectMessageData(expected);
}

TEST_F(TestAliroUwbMsgBuilder, add_16bit_attribute)
{
	size_t payload_len = 2;
	createBuilder(payload_len);
	EXPECT_TRUE(aliro_uwb_msg_add_16bit_attribute(&builder, 0xAB, 0xCDEF));

	EXPECT_EQ(builder.message->len, ALIRO_ATTRIBUTE_HEADER_LENGTH + payload_len);

	const std::vector<uint8_t> expected = { /* Attribute ID */ 0xAB,
						/* Length */ 0x2, /* Value*/ 0xCD, 0xEF };
	expectMessageData(expected);
}

TEST_F(TestAliroUwbMsgBuilder, add_32bit_attribute)
{
	size_t payload_len = 4;
	createBuilder(payload_len);
	EXPECT_TRUE(aliro_uwb_msg_add_32bit_attribute(&builder, 0xAB, 0x12345678));
	EXPECT_EQ(builder.message->len, ALIRO_ATTRIBUTE_HEADER_LENGTH + payload_len);

	const std::vector<uint8_t> expected = {
		/* Attribute ID */ 0xAB,
		/* Length */ 0x4,	 /* Value*/ 0x12, 0x34, 0x56, 0x78
	};
	expectMessageData(expected);
}

TEST_F(TestAliroUwbMsgBuilder, add_64bit_attribute)
{
	size_t payload_len = 8;
	createBuilder(payload_len);
	EXPECT_TRUE(aliro_uwb_msg_add_64bit_attribute(&builder, 0xCD, 0x12345678ABCDEF90));
	EXPECT_EQ(builder.message->len, ALIRO_ATTRIBUTE_HEADER_LENGTH + payload_len);

	const std::vector<uint8_t> expected = {
		/* Attribute ID */ 0xCD,
		/* Length */ 0x8,
		/* Value*/ 0x12,	 0x34, 0x56, 0x78, 0xAB, 0xCD, 0xEF, 0x90
	};
	expectMessageData(expected);
}

TEST_F(TestAliroUwbMsgBuilder, add_16bit_array_attribute_with_zero_length_fails)
{
	const uint16_t values[] = { 0x1234, 0x5678 };
	createBuilder(4);
	EXPECT_FALSE(aliro_uwb_msg_add_16bit_array_attribute(&builder, 0xAB, 0, values));
}

TEST_F(TestAliroUwbMsgBuilder, add_16bit_array_attribute_with_null_array_fails)
{
	createBuilder(4);
	EXPECT_FALSE(aliro_uwb_msg_add_16bit_array_attribute(&builder, 0xAB, 2, nullptr));
}

TEST_F(TestAliroUwbMsgBuilder, add_16bit_array_attribute)
{
	/* Payload length of 4: ID, Length and 4 bytes value */
	size_t number_of_elements = 2;
	const uint16_t values[] = { 0x1234, 0x5678 };
	createBuilder(number_of_elements * 2);
	EXPECT_TRUE(aliro_uwb_msg_add_16bit_array_attribute(&builder, 0xAB, number_of_elements,
							    values));
	EXPECT_EQ(builder.message->len, ALIRO_ATTRIBUTE_HEADER_LENGTH + number_of_elements * 2);

	const std::vector<uint8_t> expected = {
		/* Attribute ID */ 0xAB,
		/* Length */ 0x4,	 /* Value*/ 0x12, 0x34, 0x56, 0x78
	};
	expectMessageData(expected);
}

TEST_F(TestAliroUwbMsgBuilder, adding_attribute_bigger_than_payload_length_fails)
{
	/* Builder with a payload len of 1. Meaning an effective capacity of ATTRIBUTE_HEADER_LENGTH
	 * + 1 */
	createBuilder(1);
	EXPECT_FALSE(aliro_uwb_msg_add_32bit_attribute(&builder, 0xAB, 0x12345689));
}

TEST_F(TestAliroUwbMsgBuilder, full_msg_writing)
{
	/*
	Each attribute value is prefixed with id + length so:
	Attribute 1 (8 bit): 3 bytes
	Attribute 2 (16 bit): 4 bytes
	Attribute 3 (32 bit): 6 bytes
	Attribute 4 (16 bit array of 2 elements): 6 bytes
	Total: 19 bytes
	*/
	size_t payload_len = 19;
	createBuilder(payload_len);
	uint8_t protocol = 0x1;
	uint8_t message_id = 0x2;
	uint16_t short_arr[] = { 0x1234, 0x5678 };

	aliro_uwb_msg_add_header(&builder, protocol, message_id, payload_len);
	EXPECT_TRUE(aliro_uwb_msg_add_8bit_attribute(&builder, 0xAB, 0xCD));
	EXPECT_TRUE(aliro_uwb_msg_add_16bit_attribute(&builder, 0xEF, 0x1234));
	EXPECT_TRUE(aliro_uwb_msg_add_32bit_attribute(&builder, 0x12, 0x345678AB));
	EXPECT_TRUE(aliro_uwb_msg_add_16bit_array_attribute(&builder, 0x12, 2, short_arr));

	EXPECT_EQ(builder.message->len, ALIRO_HEADER_LENGTH + payload_len);

	const std::vector<uint8_t> expected = { /* Protocol */
						0x01,
						/* Message ID*/
						0x02,
						/* Payload length */
						0x00, 0x13,
						/* Attribute 1 (8 bit): ID, Length, Value */
						0xAB, 0x01, 0xCD,
						/* Attribute 2 (16 bit): ID, Length, Value */
						0xEF, 0x02, 0x12, 0x34,
						/* Attribute 3 (32 bit): ID, Length, Value */
						0x12, 0x04, 0x34, 0x56, 0x78, 0xAB,
						/* Attribute 4 (16 bit array of 2 elements): ID,
						   Length, Value */
						0x12, 0x04, 0x12, 0x34, 0x56, 0x78
	};
	expectMessageData(expected);
}

TEST_F(TestAliroUwbMsgBuilder, config_id)
{
	size_t config_id_count = 2;
	uint16_t config_ids[] = { 0x1, 0x2 };
	createSingleAttrBuilder(config_id_count * 2);

	EXPECT_TRUE(aliro_uwb_msg_add_config_ids(&builder, config_id_count, config_ids));

	expectAttr(ALIRO_UWB_RANGING_SERVICE_ATTR_CONFIGURATION_IDENTIFIER, 0x4,
		   { 0x00, 0x01, 0x00, 0x02 });
}

TEST_F(TestAliroUwbMsgBuilder, pulsehape_combos)
{
	size_t combo_count = 3;
	uint8_t combos[] = { 0x01, 0x10, 0x11 };
	createSingleAttrBuilder(combo_count);

	EXPECT_TRUE(aliro_uwb_msg_add_pulsehape_combos(&builder, combo_count, combos));

	expectAttr(ALIRO_UWB_RANGING_SERVICE_ATTR_PULSE_SHAPE_COMBO, 0x03,
		   {
			   0x01,
			   0x10,
			   0x11,
		   });
}

TEST_F(TestAliroUwbMsgBuilder, channel_bitmask)
{
	addByteAttributeTest(ALIRO_UWB_RANGING_SERVICE_ATTR_CHANNEL_BITMASK,
			     aliro_uwb_msg_add_channel_bitmask);
}

TEST_F(TestAliroUwbMsgBuilder, session_id)
{
	addIntAttributeTest(ALIRO_UWB_RANGING_SERVICE_ATTR_SESSION_IDENTIFIER,
			    aliro_uwb_msg_add_session_id);
}

TEST_F(TestAliroUwbMsgBuilder, ran_multiplier)
{
	addByteAttributeTest(ALIRO_UWB_RANGING_SERVICE_ATTR_RAN_MULTIPLIER,
			     aliro_uwb_msg_add_ran_multiplier);
}

TEST_F(TestAliroUwbMsgBuilder, chaps_per_slot)
{
	addByteAttributeTest(ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_CHAPS_PER_SLOT,
			     aliro_uwb_msg_add_chaps_per_slot);
}

TEST_F(TestAliroUwbMsgBuilder, responder_nodes_count)
{
	addByteAttributeTest(ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_RESPONDERS_NODES,
			     aliro_uwb_msg_add_responder_nodes_count);
}

TEST_F(TestAliroUwbMsgBuilder, slots_per_round)
{
	addByteAttributeTest(ALIRO_UWB_RANGING_SERVICE_ATTR_NUMBER_SLOTS_PER_ROUND,
			     aliro_uwb_msg_add_slots_per_round);
}

TEST_F(TestAliroUwbMsgBuilder, sync_code_index_bitmask)
{
	addIntAttributeTest(ALIRO_UWB_RANGING_SERVICE_ATTR_SYNC_CODE_INDEX_BITMASK,
			    aliro_uwb_msg_add_sync_code_index_bitmask);
}

TEST_F(TestAliroUwbMsgBuilder, hopping_config_bitmask)
{
	addByteAttributeTest(ALIRO_UWB_RANGING_SERVICE_ATTR_HOPPING_CONFIGURATION_BITMASK,
			     aliro_uwb_msg_add_hopping_config_bitmask);
}

TEST_F(TestAliroUwbMsgBuilder, mac_mode)
{
	addByteAttributeTest(ALIRO_UWB_RANGING_SERVICE_ATTR_MAC_MODE, aliro_uwb_msg_add_mac_mode);
}

TEST_F(TestAliroUwbMsgBuilder, status)
{
	addByteAttributeTest(ALIRO_UWB_RANGING_SERVICE_ATTR_STATUS, aliro_uwb_msg_add_status);
}

TEST_F(TestAliroUwbMsgBuilder, error)
{
	addByteAttributeTest(ALIRO_UWB_MESSAGE_NOTIFICATION_EVENT_ATTR_GENERAL_ERROR,
			     aliro_uwb_msg_add_error);
}
