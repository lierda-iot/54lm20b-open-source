/*
 * Copyright (c) 2025 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

// Aliro UWB secure-ranging protocol implementation (M1–M4 BLE message exchange).
// Faithfully ported from QM35 aliro_uwb_adapter, with cherry backend removed.

#include "aliro_proto.h"

#include <zephyr/logging/log.h>
#include <zephyr/sys/byteorder.h>
#include <cstring>
#include <errno.h>

LOG_MODULE_DECLARE(uwb_mk8000, CONFIG_DOOR_LOCK_ALIRO_UWB_LOG_LEVEL);

namespace Aliro::Uwb {

// ============================================================================
// Aliro UWB Message Wire-Format Constants (from msg_spec.h)
// ============================================================================

static constexpr uint8_t ALIRO_HEADER_LENGTH = 4;
static constexpr uint8_t ALIRO_ATTRIBUTE_HEADER_LENGTH = 2;

// Protocol types
enum ProtocolType : uint8_t {
	PROTOCOL_TYPE_UWB_RANGING_SERVICE = 0x01,
};

// Message IDs (ranging service)
enum MessageId : uint8_t {
	MESSAGE_SETUP_M1 = 0x00,
	MESSAGE_SETUP_M2 = 0x01,
	MESSAGE_SETUP_M3 = 0x02,
	MESSAGE_SETUP_M4 = 0x03,
	MESSAGE_SUSPEND_REQUEST = 0x04,
	MESSAGE_SUSPEND_RESPONSE = 0x05,
	MESSAGE_RESUME_REQUEST = 0x06,
	MESSAGE_RESUME_RESPONSE = 0x07,
};

// Attribute IDs
enum AttributeId : uint8_t {
	ATTR_CONFIGURATION_IDENTIFIER = 0x00,
	ATTR_PULSE_SHAPE_COMBO = 0x01,
	ATTR_SESSION_IDENTIFIER = 0x02,
	ATTR_CHANNEL_BITMASK = 0x03,
	ATTR_RAN_MULTIPLIER = 0x04,
	ATTR_SLOT_BITMASK = 0x05,
	ATTR_SYNC_CODE_INDEX_BITMASK = 0x06,
	ATTR_SYNC_CODE_INDEX = 0x07,
	ATTR_HOPPING_CONFIGURATION_BITMASK = 0x08,
	ATTR_NUMBER_CHAPS_PER_SLOT = 0x09,
	ATTR_NUMBER_RESPONDERS_NODES = 0x0A,
	ATTR_NUMBER_SLOTS_PER_ROUND = 0x0B,
	ATTR_STS_INDEX0 = 0x0C,
	ATTR_UWB_TIME0 = 0x0D,
	ATTR_HOP_MODE_KEY = 0x0E,
	ATTR_MAC_MODE = 0x0F,
	ATTR_VENDOR_SPECIFIC = 0x10,
	ATTR_STATUS = 0x11,
};

// Status values
static constexpr uint8_t STATUS_ACCEPT = 0;
static constexpr uint8_t STATUS_REJECT = 1;

// Attribute required-mask bits (position = attribute ID)
static constexpr uint32_t M2_MASK =
	(1U << ATTR_CONFIGURATION_IDENTIFIER) | (1U << ATTR_PULSE_SHAPE_COMBO) |
	(1U << ATTR_CHANNEL_BITMASK) | (1U << ATTR_SYNC_CODE_INDEX_BITMASK) |
	(1U << ATTR_RAN_MULTIPLIER) | (1U << ATTR_SLOT_BITMASK) |
	(1U << ATTR_HOPPING_CONFIGURATION_BITMASK);

static constexpr uint32_t M2_VENDOR_MASK = M2_MASK | (1U << ATTR_VENDOR_SPECIFIC);

static constexpr uint32_t M4_MASK =
	(1U << ATTR_STS_INDEX0) | (1U << ATTR_UWB_TIME0) | (1U << ATTR_HOP_MODE_KEY) |
	(1U << ATTR_SYNC_CODE_INDEX);

static constexpr uint32_t RESUME_RESPONSE_MASK = (1U << ATTR_STS_INDEX0) | (1U << ATTR_UWB_TIME0);

// Protocol constants (from spec + earlier extraction)
static constexpr uint8_t ALIRO_NUMBER_SLOTS_PER_ROUND_DEFAULT = 12;
static constexpr uint8_t ALIRO_NUMBER_RESPONDERS_NODES = 1;
static constexpr uint16_t RAN_MULTIPLIER_TO_MS_FACTOR = 96;
static constexpr uint16_t CHAPS_TO_SLOT_DURATION_FACTOR = 400;

// Hopping: CCC bit definitions (from extraction)
static constexpr uint8_t CCC_HOP_AES = (1U << 0);
static constexpr uint8_t CCC_HOP_DEFAULT = (1U << 1);
static constexpr uint8_t CCC_HOP_ADAPTIVE = (1U << 2);
static constexpr uint8_t CCC_HOP_CONTINUOUS = (1U << 3);
static constexpr uint8_t CCC_HOP_NO_HOPPING = (1U << 4);

// Hopping mode enum (maps to UWBS/FIRA format, lines 762-778 types_sess_cfg.h)
enum HopMode : uint8_t {
	HOP_MODE_DISABLE = 0x00,
	HOP_MODE_ALIRO_CONT_DEF_SEQ = 0xA1,
	HOP_MODE_ALIRO_ADAP_DEF_SEQ = 0xA3,
};

// CCC ↔ FIRA hopping bitmask conversion (from extraction: CCC_2_FIRA = value>>3, FIRA_2_CCC = value<<3)
static inline uint8_t CccToFira(uint8_t ccc) { return ccc >> 3; }
static inline uint8_t FiraToCcc(uint8_t fira) { return fira << 3; }

// Slot bitmask → chaps_per_slot mapping (from extraction: b0=3, b1=4, b2=6, b3=8, b4=9, b5=12, b6=24)
static constexpr uint8_t SlotBitmaskToChaps[] = {3, 4, 6, 8, 9, 12, 24};

// ============================================================================
// TLV Builder/Parser Helpers
// ============================================================================

struct TlvBuilder {
	uint8_t *buf;
	size_t cap;
	size_t len;

	bool AddHeader(uint8_t protocol, uint8_t id, uint16_t payloadLen)
	{
		if (len + ALIRO_HEADER_LENGTH > cap)
			return false;
		buf[len++] = protocol;
		buf[len++] = id;
		buf[len++] = (payloadLen >> 8) & 0xFF;
		buf[len++] = payloadLen & 0xFF;
		return true;
	}

	bool Add8(uint8_t attrId, uint8_t value)
	{
		if (len + ALIRO_ATTRIBUTE_HEADER_LENGTH + 1 > cap)
			return false;
		buf[len++] = attrId;
		buf[len++] = 1;
		buf[len++] = value;
		return true;
	}

	bool Add16(uint8_t attrId, uint16_t value)
	{
		if (len + ALIRO_ATTRIBUTE_HEADER_LENGTH + 2 > cap)
			return false;
		buf[len++] = attrId;
		buf[len++] = 2;
		buf[len++] = (value >> 8) & 0xFF;
		buf[len++] = value & 0xFF;
		return true;
	}

	bool Add32(uint8_t attrId, uint32_t value)
	{
		if (len + ALIRO_ATTRIBUTE_HEADER_LENGTH + 4 > cap)
			return false;
		buf[len++] = attrId;
		buf[len++] = 4;
		buf[len++] = (value >> 24) & 0xFF;
		buf[len++] = (value >> 16) & 0xFF;
		buf[len++] = (value >> 8) & 0xFF;
		buf[len++] = value & 0xFF;
		return true;
	}

	bool Add16Array(uint8_t attrId, size_t count, const uint16_t *values)
	{
		if (count == 0 || !values)
			return false;
		size_t attrLen = count * 2;
		if (len + ALIRO_ATTRIBUTE_HEADER_LENGTH + attrLen > cap)
			return false;
		buf[len++] = attrId;
		buf[len++] = attrLen;
		for (size_t i = 0; i < count; i++) {
			buf[len++] = (values[i] >> 8) & 0xFF;
			buf[len++] = values[i] & 0xFF;
		}
		return true;
	}

	bool Add8Array(uint8_t attrId, size_t count, const uint8_t *values)
	{
		if (count == 0 || !values)
			return false;
		if (len + ALIRO_ATTRIBUTE_HEADER_LENGTH + count > cap)
			return false;
		buf[len++] = attrId;
		buf[len++] = count;
		memcpy(&buf[len], values, count);
		len += count;
		return true;
	}
};

struct TlvParser {
	const uint8_t *data;
	size_t length;
	size_t offset;

	struct Attribute {
		uint8_t id;
		uint8_t length;
		const uint8_t *value;
	};

	Attribute *GetNext(Attribute *attr)
	{
		if (offset >= length)
			return nullptr;
		attr->id = data[offset];
		attr->length = data[offset + 1];
		attr->value = &data[offset + ALIRO_ATTRIBUTE_HEADER_LENGTH];
		offset += ALIRO_ATTRIBUTE_HEADER_LENGTH + attr->length;
		if (offset > length) {
			offset = length;
			return nullptr;
		}
		return attr;
	}

	bool Get8(const Attribute *attr, uint8_t expected_len, uint8_t *out)
	{
		if (attr->length != expected_len)
			return false;
		*out = attr->value[0];
		return true;
	}

	bool Get16(const Attribute *attr, uint8_t expected_len, uint16_t *out)
	{
		if (attr->length != expected_len)
			return false;
		*out = ((uint16_t)attr->value[0] << 8) | attr->value[1];
		return true;
	}

	bool Get32(const Attribute *attr, uint8_t expected_len, uint32_t *out)
	{
		if (attr->length != expected_len)
			return false;
		*out = ((uint32_t)attr->value[0] << 24) | ((uint32_t)attr->value[1] << 16) |
		       ((uint32_t)attr->value[2] << 8) | attr->value[3];
		return true;
	}

	bool Get64(const Attribute *attr, uint8_t expected_len, uint64_t *out)
	{
		if (attr->length != expected_len)
			return false;
		*out = ((uint64_t)attr->value[0] << 56) | ((uint64_t)attr->value[1] << 48) |
		       ((uint64_t)attr->value[2] << 40) | ((uint64_t)attr->value[3] << 32) |
		       ((uint64_t)attr->value[4] << 24) | ((uint64_t)attr->value[5] << 16) |
		       ((uint64_t)attr->value[6] << 8) | attr->value[7];
		return true;
	}
};

// ============================================================================
// AliroProtocol Implementation
// ============================================================================

void AliroProtocol::Reset()
{
	mState = State::Created;
	mParams = {};
	mUrsk = {};
	mVersion = 0;
	mTimeOffsetUs = 0;
	mConfigured = false;
}

void AliroProtocol::Configure(uint32_t sessionId, const CryptoTypes::Ursk &ursk, ProtocolVersion version)
{
	mParams.sessionId = sessionId;
	mUrsk = ursk;
	mVersion = version;
	mConfigured = true;
	mState = State::Created;
	LOG_DBG("Protocol configured: sessionId=%u, version=0x%04x", sessionId, version);
}

size_t AliroProtocol::BuildM1(uint8_t *out, size_t cap)
{
	if (!mConfigured || mState != State::Created) {
		LOG_ERR("BuildM1: not configured or wrong state");
		return 0;
	}
	if (!mCaps.valid || mCaps.configIdCount == 0 || mCaps.pulseShapeComboCount == 0) {
		LOG_ERR("BuildM1: device capabilities not available");
		return 0;
	}

	// M1 attributes (in order): CONFIG_IDENTIFIER (16-bit array), PULSE_SHAPE_COMBO (8-bit array),
	// CHANNEL_BITMASK, SESSION_IDENTIFIER. All sourced from the device caps snapshot.
	size_t payloadLen = 0;
	payloadLen += ALIRO_ATTRIBUTE_HEADER_LENGTH + mCaps.configIdCount * 2;
	payloadLen += ALIRO_ATTRIBUTE_HEADER_LENGTH + mCaps.pulseShapeComboCount;
	payloadLen += ALIRO_ATTRIBUTE_HEADER_LENGTH + 1; // CHANNEL_BITMASK
	payloadLen += ALIRO_ATTRIBUTE_HEADER_LENGTH + 4; // SESSION_IDENTIFIER

	TlvBuilder builder{out, cap, 0};
	if (!builder.AddHeader(PROTOCOL_TYPE_UWB_RANGING_SERVICE, MESSAGE_SETUP_M1, payloadLen))
		return 0;
	if (!builder.Add16Array(ATTR_CONFIGURATION_IDENTIFIER, mCaps.configIdCount, mCaps.configIds))
		return 0;
	if (!builder.Add8Array(ATTR_PULSE_SHAPE_COMBO, mCaps.pulseShapeComboCount, mCaps.pulseShapeCombos))
		return 0;
	if (!builder.Add8(ATTR_CHANNEL_BITMASK, mCaps.channelBitmask))
		return 0;
	if (!builder.Add32(ATTR_SESSION_IDENTIFIER, mParams.sessionId))
		return 0;

	// ---- Full parameter dump: M1 SENT (lock -> phone), advertises lock caps ----
	LOG_INF("===== M1 SENT (lock->phone) =====");
	for (uint8_t i = 0; i < mCaps.configIdCount; i++)
		LOG_INF("  [0] CONFIG_IDENTIFIER[%u]      = 0x%04x", i, mCaps.configIds[i]);
	for (uint8_t i = 0; i < mCaps.pulseShapeComboCount; i++)
		LOG_INF("  [1] PULSE_SHAPE_COMBO[%u]      = 0x%02x", i, mCaps.pulseShapeCombos[i]);
	LOG_INF("  [3] CHANNEL_BITMASK           = 0x%02x", mCaps.channelBitmask);
	LOG_INF("  [2] SESSION_IDENTIFIER        = 0x%08x (%u)", mParams.sessionId, mParams.sessionId);

	mState = State::M1Sent;
	LOG_INF("Built M1: %zu bytes", builder.len);
	return builder.len;
}

AliroProtocol::Result AliroProtocol::HandleMessage(const uint8_t *data, size_t length)
{
	Result result{};

	if (!mConfigured) {
		LOG_ERR("HandleMessage: not configured");
		result.status = -EINVAL;
		return result;
	}

	if (length < ALIRO_HEADER_LENGTH) {
		LOG_ERR("HandleMessage: message too short");
		result.status = -EINVAL;
		return result;
	}

	uint8_t protocol = data[0];
	uint8_t messageId = data[1];
	uint16_t payloadLen = ((uint16_t)data[2] << 8) | data[3];

	if (payloadLen != (length - ALIRO_HEADER_LENGTH)) {
		LOG_ERR("HandleMessage: payload length mismatch");
		result.status = -EINVAL;
		return result;
	}

	if (protocol != PROTOCOL_TYPE_UWB_RANGING_SERVICE) {
		LOG_WRN("HandleMessage: unsupported protocol %u", protocol);
		result.status = -ENOTSUP;
		return result;
	}

	LOG_DBG("HandleMessage: id=%u, len=%zu, state=%u", messageId, length, (uint8_t)mState);

	switch (messageId) {
	case MESSAGE_SETUP_M2:
		result.status = HandleM2(&data[ALIRO_HEADER_LENGTH], payloadLen, result);
		break;
	case MESSAGE_SETUP_M4:
		result.status = HandleM4(&data[ALIRO_HEADER_LENGTH], payloadLen, result);
		break;
	case MESSAGE_SUSPEND_REQUEST:
		result.status = HandleSuspendRequest(&data[ALIRO_HEADER_LENGTH], payloadLen, result);
		break;
	case MESSAGE_SUSPEND_RESPONSE:
		result.status = HandleSuspendResponse(&data[ALIRO_HEADER_LENGTH], payloadLen, result);
		break;
	case MESSAGE_RESUME_REQUEST:
		result.status = HandleResumeRequest(&data[ALIRO_HEADER_LENGTH], payloadLen, result);
		break;
	case MESSAGE_RESUME_RESPONSE:
		result.status = HandleResumeResponse(&data[ALIRO_HEADER_LENGTH], payloadLen, result);
		break;
	default:
		LOG_WRN("HandleMessage: unsupported message id %u", messageId);
		result.status = -ENOTSUP;
		break;
	}

	return result;
}

int AliroProtocol::HandleM2(const uint8_t *attrs, size_t attrsLen, Result &result)
{
	if (mState != State::M1Sent) {
		LOG_ERR("HandleM2: wrong state %u", (uint8_t)mState);
		return -EINVAL;
	}
	if (!mCaps.valid) {
		LOG_ERR("HandleM2: device capabilities not available");
		return -EINVAL;
	}

	// Parse M2 attributes and build received_mask
	TlvParser parser{attrs, attrsLen, 0};
	TlvParser::Attribute attr;
	uint32_t receivedMask = 0;

	// Temporaries for M2 parse
	uint16_t config_id = 0;
	uint8_t pulse_shape = 0;
	uint8_t channel_bitmask = 0;
	uint32_t sync_code_bitmask = 0;
	uint8_t ran_multiplier = 0;
	uint8_t slot_bitmask = 0;
	uint8_t hopping_config_bitmask = 0;

	while (parser.GetNext(&attr)) {
		receivedMask |= (1U << attr.id);

		switch (attr.id) {
		case ATTR_CONFIGURATION_IDENTIFIER:
			if (!parser.Get16(&attr, 2, &config_id)) {
				LOG_ERR("M2: invalid CONFIG_ID length");
				return -EINVAL;
			}
			break;
		case ATTR_PULSE_SHAPE_COMBO:
			if (!parser.Get8(&attr, 1, &pulse_shape)) {
				LOG_ERR("M2: invalid PULSE_SHAPE length");
				return -EINVAL;
			}
			break;
		case ATTR_CHANNEL_BITMASK:
			if (!parser.Get8(&attr, 1, &channel_bitmask)) {
				LOG_ERR("M2: invalid CHANNEL_BITMASK length");
				return -EINVAL;
			}
			break;
		case ATTR_SYNC_CODE_INDEX_BITMASK:
			if (!parser.Get32(&attr, 4, &sync_code_bitmask)) {
				LOG_ERR("M2: invalid SYNC_CODE_BITMASK length");
				return -EINVAL;
			}
			break;
		case ATTR_RAN_MULTIPLIER:
			if (!parser.Get8(&attr, 1, &ran_multiplier)) {
				LOG_ERR("M2: invalid RAN_MULT length");
				return -EINVAL;
			}
			break;
		case ATTR_SLOT_BITMASK:
			if (!parser.Get8(&attr, 1, &slot_bitmask)) {
				LOG_ERR("M2: invalid SLOT_BITMASK length");
				return -EINVAL;
			}
			break;
		case ATTR_HOPPING_CONFIGURATION_BITMASK:
			if (!parser.Get8(&attr, 1, &hopping_config_bitmask)) {
				LOG_ERR("M2: invalid HOPPING_BITMASK length");
				return -EINVAL;
			}
			break;
		case ATTR_VENDOR_SPECIFIC:
			// Vendor attribute is optional, just log
			LOG_DBG("M2: vendor attribute present");
			break;
		default:
			LOG_WRN("M2: unknown attribute %u", attr.id);
			break;
		}
	}

	// ---- Full parameter dump: M2 RECV (phone -> lock), RAW as received ----
	LOG_INF("===== M2 RECV (phone->lock) =====");
	LOG_INF("  [0] CONFIGURATION_IDENTIFIER  = 0x%04x", config_id);
	LOG_INF("  [1] PULSE_SHAPE_COMBO         = 0x%02x", pulse_shape);
	LOG_INF("  [3] CHANNEL_BITMASK           = 0x%02x", channel_bitmask);
	LOG_INF("  [6] SYNC_CODE_INDEX_BITMASK   = 0x%08x", sync_code_bitmask);
	LOG_INF("  [4] RAN_MULTIPLIER            = %u", ran_multiplier);
	LOG_INF("  [5] SLOT_BITMASK              = 0x%02x", slot_bitmask);
	LOG_INF("  [8] HOPPING_CONFIG_BITMASK    = 0x%02x", hopping_config_bitmask);
	LOG_INF("  received_mask                 = 0x%08x", receivedMask);

	// Validate received mask
	if (receivedMask != M2_MASK && receivedMask != M2_VENDOR_MASK) {
		LOG_ERR("M2: attribute mask mismatch: got 0x%08x, expected 0x%08x or 0x%08x",
			receivedMask, M2_MASK, M2_VENDOR_MASK);
		return -EINVAL;
	}

	// Decode CHANNEL_BITMASK: 0x01→5, 0x02→9
	uint8_t channel = 0;
	if (channel_bitmask == 0x01) {
		channel = 5;
	} else if (channel_bitmask == 0x02) {
		channel = 9;
	} else {
		LOG_ERR("M2: invalid channel bitmask 0x%02x", channel_bitmask);
		return -EINVAL;
	}

	// RAN_MULTIPLIER: selected = max(received, min_ran_multiplier)
	uint8_t min_ran = mCaps.minRanMultiplier;
	uint8_t selected_ran = (ran_multiplier > min_ran) ? ran_multiplier : min_ran;
	uint16_t ranging_duration_ms = RAN_MULTIPLIER_TO_MS_FACTOR * selected_ran;

	// SLOT_BITMASK: AND with local caps, pick first set bit, map to chaps
	uint8_t chaps = 0;
	uint8_t compatible_slots = slot_bitmask & mCaps.slotBitmask;
	for (int i = 0; i < 7; i++) {
		if (compatible_slots & (1U << i)) {
			chaps = SlotBitmaskToChaps[i];
			break;
		}
	}
	if (chaps == 0) {
		LOG_ERR("M2: no compatible slot (peer=0x%02x, caps=0x%02x)", slot_bitmask,
			mCaps.slotBitmask);
		return -EINVAL;
	}
	uint16_t slot_duration_rstu = CHAPS_TO_SLOT_DURATION_FACTOR * chaps;

	// HOPPING negotiation:
	// compatible = (peer_bitmask >> 3) & caps.hopping_config_bitmask  [both in internal/FIRA form]
	// Reader preferences (in order): DISABLED (NO_HOPPING), CONTINUOUS|DEFAULT, ADAPTIVE|DEFAULT.
	// Pick the first fully-supported one; the value sent back in M3 is FIRA_2_CCC(chosen).
	uint8_t compatible_hop = CccToFira(hopping_config_bitmask) & mCaps.hoppingConfigBitmask;
	uint8_t hopping_mode = HOP_MODE_DISABLE;
	uint8_t negotiated_hop_cfg = 0;

	if ((compatible_hop & CCC_HOP_NO_HOPPING) == CCC_HOP_NO_HOPPING) {
		hopping_mode = HOP_MODE_DISABLE;
		negotiated_hop_cfg = FiraToCcc(CCC_HOP_NO_HOPPING);
	} else if ((compatible_hop & (CCC_HOP_CONTINUOUS | CCC_HOP_DEFAULT)) ==
		   (CCC_HOP_CONTINUOUS | CCC_HOP_DEFAULT)) {
		hopping_mode = HOP_MODE_ALIRO_CONT_DEF_SEQ;
		negotiated_hop_cfg = FiraToCcc(CCC_HOP_CONTINUOUS | CCC_HOP_DEFAULT);
	} else if ((compatible_hop & (CCC_HOP_ADAPTIVE | CCC_HOP_DEFAULT)) ==
		   (CCC_HOP_ADAPTIVE | CCC_HOP_DEFAULT)) {
		hopping_mode = HOP_MODE_ALIRO_ADAP_DEF_SEQ;
		negotiated_hop_cfg = FiraToCcc(CCC_HOP_ADAPTIVE | CCC_HOP_DEFAULT);
	} else {
		LOG_ERR("M2: no compatible hopping config (peer=0x%02x, caps=0x%02x)",
			hopping_config_bitmask, mCaps.hoppingConfigBitmask);
		return -EINVAL;
	}

	// Store negotiated params
	(void)sync_code_bitmask; // peer's advertised set is informational; M3 sends ours
	mParams.configId = config_id;
	mParams.pulseShapeCombo = pulse_shape;
	mParams.channel = channel;
	mParams.ranMultiplier = selected_ran;
	mParams.rangingDurationMs = ranging_duration_ms;
	mParams.chapsPerSlot = chaps;
	mParams.slotDurationRstu = slot_duration_rstu;
	// M3 advertises OUR supported sync-code indices (the M2 value is informational).
	mParams.syncCodeBitmask = mCaps.syncCodeIndexBitmask;
	mParams.hoppingMode = hopping_mode;
	mParams.hoppingConfigBitmask = negotiated_hop_cfg;
	mParams.slotsPerRound = ALIRO_NUMBER_SLOTS_PER_ROUND_DEFAULT;
	// MAC mode: prefer 1 active ranging round (mac_mode 0) when caps support it.
	mParams.macMode = (mCaps.macModes & 0x01) ? 0 : 1;

	LOG_INF("M2: negotiated: cfg=%u, pulse=%u, ch=%u, ran_mult=%u (%u ms), chaps=%u (%u rstu), hop_mode=%u",
		config_id, pulse_shape, channel, selected_ran, ranging_duration_ms, chaps, slot_duration_rstu,
		hopping_mode);

	// Build M3 response
	size_t payloadLen = 0;
	payloadLen += ALIRO_ATTRIBUTE_HEADER_LENGTH + 1; // RAN_MULTIPLIER
	payloadLen += ALIRO_ATTRIBUTE_HEADER_LENGTH + 1; // NUMBER_CHAPS_PER_SLOT
	payloadLen += ALIRO_ATTRIBUTE_HEADER_LENGTH + 1; // NUMBER_RESPONDERS_NODES
	payloadLen += ALIRO_ATTRIBUTE_HEADER_LENGTH + 1; // NUMBER_SLOTS_PER_ROUND
	payloadLen += ALIRO_ATTRIBUTE_HEADER_LENGTH + 4; // SYNC_CODE_INDEX_BITMASK
	payloadLen += ALIRO_ATTRIBUTE_HEADER_LENGTH + 1; // HOPPING_CONFIGURATION_BITMASK
	payloadLen += ALIRO_ATTRIBUTE_HEADER_LENGTH + 1; // MAC_MODE

	TlvBuilder builder{result.response, kMaxMessageLen, 0};
	if (!builder.AddHeader(PROTOCOL_TYPE_UWB_RANGING_SERVICE, MESSAGE_SETUP_M3, payloadLen))
		return -ENOMEM;
	if (!builder.Add8(ATTR_RAN_MULTIPLIER, selected_ran))
		return -ENOMEM;
	if (!builder.Add8(ATTR_NUMBER_CHAPS_PER_SLOT, chaps))
		return -ENOMEM;
	if (!builder.Add8(ATTR_NUMBER_RESPONDERS_NODES, ALIRO_NUMBER_RESPONDERS_NODES))
		return -ENOMEM;
	if (!builder.Add8(ATTR_NUMBER_SLOTS_PER_ROUND, ALIRO_NUMBER_SLOTS_PER_ROUND_DEFAULT))
		return -ENOMEM;
	if (!builder.Add32(ATTR_SYNC_CODE_INDEX_BITMASK, mParams.syncCodeBitmask))
		return -ENOMEM;
	if (!builder.Add8(ATTR_HOPPING_CONFIGURATION_BITMASK, negotiated_hop_cfg))
		return -ENOMEM;
	if (!builder.Add8(ATTR_MAC_MODE, mParams.macMode))
		return -ENOMEM;

	// ---- Full parameter dump: M3 SENT (lock -> phone) ----
	LOG_INF("===== M3 SENT (lock->phone) =====");
	LOG_INF("  [4]  RAN_MULTIPLIER           = %u", selected_ran);
	LOG_INF("  [9]  NUMBER_CHAPS_PER_SLOT     = %u", chaps);
	LOG_INF("  [10] NUMBER_RESPONDERS_NODES   = %u", ALIRO_NUMBER_RESPONDERS_NODES);
	LOG_INF("  [11] NUMBER_SLOTS_PER_ROUND    = %u", ALIRO_NUMBER_SLOTS_PER_ROUND_DEFAULT);
	LOG_INF("  [6]  SYNC_CODE_INDEX_BITMASK   = 0x%08x", mParams.syncCodeBitmask);
	LOG_INF("  [8]  HOPPING_CONFIG_BITMASK    = 0x%02x", negotiated_hop_cfg);
	LOG_INF("  [15] MAC_MODE                  = %u", mParams.macMode);

	result.hasResponse = true;
	result.responseLen = builder.len;
	mState = State::M3Sent;
	result.stateChanged = true;
	result.state = mState;

	LOG_INF("Built M3: %zu bytes", builder.len);
	return 0;
}

int AliroProtocol::HandleM4(const uint8_t *attrs, size_t attrsLen, Result &result)
{
	if (mState != State::M3Sent) {
		LOG_ERR("HandleM4: wrong state %u", (uint8_t)mState);
		return -EINVAL;
	}

	// Parse M4 attributes
	TlvParser parser{attrs, attrsLen, 0};
	TlvParser::Attribute attr;
	uint32_t receivedMask = 0;

	uint32_t sts_index0 = 0;
	uint64_t uwb_time0 = 0;
	uint32_t hop_mode_key = 0;
	uint8_t sync_code_index = 0;

	while (parser.GetNext(&attr)) {
		receivedMask |= (1U << attr.id);

		switch (attr.id) {
		case ATTR_STS_INDEX0:
			if (!parser.Get32(&attr, 4, &sts_index0)) {
				LOG_ERR("M4: invalid STS_INDEX0 length");
				return -EINVAL;
			}
			break;
		case ATTR_UWB_TIME0:
			if (!parser.Get64(&attr, 8, &uwb_time0)) {
				LOG_ERR("M4: invalid UWB_TIME0 length");
				return -EINVAL;
			}
			break;
		case ATTR_HOP_MODE_KEY:
			if (!parser.Get32(&attr, 4, &hop_mode_key)) {
				LOG_ERR("M4: invalid HOP_MODE_KEY length");
				return -EINVAL;
			}
			break;
		case ATTR_SYNC_CODE_INDEX:
			if (!parser.Get8(&attr, 1, &sync_code_index)) {
				LOG_ERR("M4: invalid SYNC_CODE_INDEX length");
				return -EINVAL;
			}
			break;
		default:
			LOG_WRN("M4: unknown attribute %u", attr.id);
			break;
		}
	}

	// Validate received mask
	if (receivedMask != M4_MASK) {
		LOG_ERR("M4: attribute mask mismatch: got 0x%08x, expected 0x%08x", receivedMask, M4_MASK);
		return -EINVAL;
	}

	// Store M4 params
	mParams.stsIndex0 = sts_index0;
	mParams.syncCodeIndex = sync_code_index;
	mParams.hopModeKey = hop_mode_key;
	mParams.hopModeKeyValid = true;

	// Compute initiation time (from extraction: if time_offset==0 → uwb_time=0, else uwb_time += time_offset)
	if (mTimeOffsetUs == 0) {
		mParams.uwbTimeUs = 0;
	} else {
		mParams.uwbTimeUs = uwb_time0 + mTimeOffsetUs;
	}

	// ---- Full parameter dump: M4 RECV (phone -> lock), RAW as received ----
	LOG_INF("===== M4 RECV (phone->lock) =====");
	LOG_INF("  [12] STS_INDEX0               = 0x%08x", sts_index0);
	LOG_INF("  [13] UWB_TIME0 (raw phone)    = 0x%016llx (%llu)",
		(unsigned long long)uwb_time0, (unsigned long long)uwb_time0);
	LOG_INF("  [14] HOP_MODE_KEY             = 0x%08x", hop_mode_key);
	LOG_INF("  [7]  SYNC_CODE_INDEX          = %u", sync_code_index);
	LOG_INF("  received_mask                 = 0x%08x", receivedMask);
	LOG_INF("  --> mTimeOffsetUs=%llu -> uwbTimeUs(used)=%llu%s",
		(unsigned long long)mTimeOffsetUs, (unsigned long long)mParams.uwbTimeUs,
		(mTimeOffsetUs == 0) ? "  (raw UWB_TIME0 forced to 0!)" : "");

	LOG_INF("M4: sts_idx=0x%08x, sync_idx=%u, hop_key=0x%08x, uwb_time=%llu",
		sts_index0, sync_code_index, hop_mode_key, (unsigned long long)mParams.uwbTimeUs);

	// ---- KDF SALT summary: the 9 RangingConfiguration fields (Figure 22-1) ----
	// These are the exact inputs the module feeds into KDF128 to derive Salt -> mURSK -> STS.
	// Any single mismatch vs the phone's salt => STS key verification fail (0x0040).
	LOG_INF("===== KDF SALT (9 fields, RangingConfiguration) =====");
	LOG_INF("  1 Selected_Protocol_Version = 0x%04x", 0x0100);
	LOG_INF("  2 Selected_UWB_Config_Id    = 0x%04x", mParams.configId);
	LOG_INF("  3 UWB_Session_Id            = 0x%08x", mParams.sessionId);
	LOG_INF("  4 STS_Index0                = 0x%08x", mParams.stsIndex0);
	LOG_INF("  5 Number_Responder_Nodes    = %u", ALIRO_NUMBER_RESPONDERS_NODES);
	LOG_INF("  6 Session_RAN_Multiplier    = %u", mParams.ranMultiplier);
	LOG_INF("  7 Number_Slot_per_Round     = %u", mParams.slotsPerRound);
	LOG_INF("  8 Number_Chaps_per_Slot     = %u", mParams.chapsPerSlot);
	LOG_INF("  9 Selected_PulseShape_Combo = 0x%02x", mParams.pulseShapeCombo);

	// Negotiation complete: signal rangingReady
	mState = State::Ranging;
	result.rangingReady = true;
	result.stateChanged = true;
	result.state = mState;

	return 0;
}

int AliroProtocol::HandleSuspendResponse(const uint8_t *attrs, size_t attrsLen, Result &result)
{
	if (mState != State::SuspendReqSent) {
		LOG_ERR("HandleSuspendResponse: wrong state %u", (uint8_t)mState);
		return -EINVAL;
	}

	// A suspend response carries a STATUS attribute (ACCEPT/REJECT).
	TlvParser parser{attrs, attrsLen, 0};
	TlvParser::Attribute attr;
	uint8_t status = STATUS_REJECT;
	bool haveStatus = false;

	while (parser.GetNext(&attr)) {
		if (attr.id == ATTR_STATUS) {
			if (!parser.Get8(&attr, 1, &status)) {
				LOG_ERR("SUSPEND_RESP: invalid STATUS length");
				return -EINVAL;
			}
			haveStatus = true;
		}
	}

	if (!haveStatus || status != STATUS_ACCEPT) {
		LOG_WRN("SUSPEND_RESP: rejected (status=%u), staying in Ranging", status);
		mState = State::Ranging;
		result.stateChanged = true;
		result.state = mState;
		return 0;
	}

	mState = State::Suspended;
	result.stateChanged = true;
	result.state = mState;
	LOG_INF("Ranging suspended (peer accepted)");
	return 0;
}

int AliroProtocol::HandleResumeResponse(const uint8_t *attrs, size_t attrsLen, Result &result)
{
	if (mState != State::ResumeReqSent) {
		LOG_ERR("HandleResumeResponse: wrong state %u", (uint8_t)mState);
		return -EINVAL;
	}

	// A resume response carries STATUS and, on accept, fresh timing (STS_INDEX0,
	// UWB_TIME0) per RESUME_RESPONSE_MASK.
	TlvParser parser{attrs, attrsLen, 0};
	TlvParser::Attribute attr;
	uint8_t status = STATUS_ACCEPT; // resume responses may omit STATUS and just carry timing
	uint32_t sts_index0 = 0;
	uint64_t uwb_time0 = 0;
	uint32_t timingMask = 0;

	while (parser.GetNext(&attr)) {
		switch (attr.id) {
		case ATTR_STATUS:
			if (!parser.Get8(&attr, 1, &status)) {
				LOG_ERR("RESUME_RESP: invalid STATUS length");
				return -EINVAL;
			}
			break;
		case ATTR_STS_INDEX0:
			if (!parser.Get32(&attr, 4, &sts_index0)) {
				LOG_ERR("RESUME_RESP: invalid STS_INDEX0 length");
				return -EINVAL;
			}
			timingMask |= (1U << ATTR_STS_INDEX0);
			break;
		case ATTR_UWB_TIME0:
			if (!parser.Get64(&attr, 8, &uwb_time0)) {
				LOG_ERR("RESUME_RESP: invalid UWB_TIME0 length");
				return -EINVAL;
			}
			timingMask |= (1U << ATTR_UWB_TIME0);
			break;
		default:
			LOG_WRN("RESUME_RESP: unknown attribute %u", attr.id);
			break;
		}
	}

	if (status != STATUS_ACCEPT) {
		LOG_WRN("RESUME_RESP: rejected (status=%u), staying Suspended", status);
		mState = State::Suspended;
		result.stateChanged = true;
		result.state = mState;
		return 0;
	}

	// Apply refreshed timing if present.
	if (timingMask == RESUME_RESPONSE_MASK) {
		mParams.stsIndex0 = sts_index0;
		if (mTimeOffsetUs == 0) {
			mParams.uwbTimeUs = 0;
		} else {
			mParams.uwbTimeUs = uwb_time0 + mTimeOffsetUs;
		}
		LOG_INF("RESUME_RESP: refreshed timing sts=0x%08x uwb_time=%llu", sts_index0,
			mParams.uwbTimeUs);
	}

	mState = State::Ranging;
	result.stateChanged = true;
	result.state = mState;
	LOG_INF("Ranging resumed (peer accepted)");
	return 0;
}

size_t AliroProtocol::BuildSuspendRequest(uint8_t *out, size_t cap)
{
	if (mState != State::Ranging) {
		LOG_ERR("BuildSuspendRequest: wrong state");
		return 0;
	}

	size_t payloadLen = ALIRO_ATTRIBUTE_HEADER_LENGTH + 4; // SESSION_IDENTIFIER
	TlvBuilder builder{out, cap, 0};
	if (!builder.AddHeader(PROTOCOL_TYPE_UWB_RANGING_SERVICE, MESSAGE_SUSPEND_REQUEST, payloadLen))
		return 0;
	if (!builder.Add32(ATTR_SESSION_IDENTIFIER, mParams.sessionId))
		return 0;

	mState = State::SuspendReqSent;
	LOG_INF("Built SUSPEND_REQUEST: %zu bytes", builder.len);
	return builder.len;
}

size_t AliroProtocol::BuildResumeRequest(uint8_t *out, size_t cap)
{
	if (mState != State::Suspended) {
		LOG_ERR("BuildResumeRequest: wrong state");
		return 0;
	}

	size_t payloadLen = ALIRO_ATTRIBUTE_HEADER_LENGTH + 4; // SESSION_IDENTIFIER
	TlvBuilder builder{out, cap, 0};
	if (!builder.AddHeader(PROTOCOL_TYPE_UWB_RANGING_SERVICE, MESSAGE_RESUME_REQUEST, payloadLen))
		return 0;
	if (!builder.Add32(ATTR_SESSION_IDENTIFIER, mParams.sessionId))
		return 0;

	mState = State::ResumeReqSent;
	LOG_INF("Built RESUME_REQUEST: %zu bytes", builder.len);
	return builder.len;
}

int AliroProtocol::HandleSuspendRequest(const uint8_t *attrs, size_t attrsLen, Result &result)
{
	if (mState != State::Ranging) {
		LOG_ERR("HandleSuspendRequest: wrong state %u", (uint8_t)mState);
		return -EINVAL;
	}

	TlvParser parser{attrs, attrsLen, 0};
	TlvParser::Attribute attr;
	uint32_t sessionId = 0;
	bool haveSessionId = false;

	while (parser.GetNext(&attr)) {
		if (attr.id == ATTR_SESSION_IDENTIFIER) {
			if (!parser.Get32(&attr, 4, &sessionId)) {
				LOG_ERR("SUSPEND_REQ: invalid SESSION_IDENTIFIER length");
				return -EINVAL;
			}
			haveSessionId = true;
		}
	}

	if (!haveSessionId || sessionId != mParams.sessionId) {
		LOG_ERR("SUSPEND_REQ: missing or mismatched session ID (expected 0x%08x, got 0x%08x)",
			mParams.sessionId, sessionId);
		return -EINVAL;
	}

	size_t payloadLen = ALIRO_ATTRIBUTE_HEADER_LENGTH + 1;
	TlvBuilder builder{result.response, kMaxMessageLen, 0};
	if (!builder.AddHeader(PROTOCOL_TYPE_UWB_RANGING_SERVICE, MESSAGE_SUSPEND_RESPONSE, payloadLen))
		return -ENOMEM;
	if (!builder.Add8(ATTR_STATUS, STATUS_ACCEPT))
		return -ENOMEM;

	result.hasResponse = true;
	result.responseLen = builder.len;
	mState = State::Suspended;
	result.stateChanged = true;
	result.state = mState;

	LOG_INF("Suspend request accepted, session suspended");
	return 0;
}

int AliroProtocol::HandleResumeRequest(const uint8_t *attrs, size_t attrsLen, Result &result)
{
	if (mState != State::Suspended) {
		LOG_ERR("HandleResumeRequest: wrong state %u", (uint8_t)mState);
		return -EINVAL;
	}

	TlvParser parser{attrs, attrsLen, 0};
	TlvParser::Attribute attr;
	uint32_t sessionId = 0;
	bool haveSessionId = false;

	while (parser.GetNext(&attr)) {
		if (attr.id == ATTR_SESSION_IDENTIFIER) {
			if (!parser.Get32(&attr, 4, &sessionId)) {
				LOG_ERR("RESUME_REQ: invalid SESSION_IDENTIFIER length");
				return -EINVAL;
			}
			haveSessionId = true;
		}
	}

	if (!haveSessionId || sessionId != mParams.sessionId) {
		LOG_ERR("RESUME_REQ: missing or mismatched session ID (expected 0x%08x, got 0x%08x)",
			mParams.sessionId, sessionId);
		return -EINVAL;
	}

	size_t payloadLen = ALIRO_ATTRIBUTE_HEADER_LENGTH + 1;
	TlvBuilder builder{result.response, kMaxMessageLen, 0};
	if (!builder.AddHeader(PROTOCOL_TYPE_UWB_RANGING_SERVICE, MESSAGE_RESUME_RESPONSE, payloadLen))
		return -ENOMEM;
	if (!builder.Add8(ATTR_STATUS, STATUS_ACCEPT))
		return -ENOMEM;

	result.hasResponse = true;
	result.responseLen = builder.len;
	mState = State::Ranging;
	result.stateChanged = true;
	result.state = mState;

	LOG_INF("Resume request accepted, session resumed");
	return 0;
}

} // namespace Aliro::Uwb
