/*
 * Copyright (c) 2025 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#pragma once

// Host-software implementation of the Aliro UWB secure-ranging protocol
// (M1..M4 BLE exchange) for the MK8000 module.
//
// The MK8000 UWB module does not parse the Aliro BLE protocol itself; like the
// QM35 path, the M1..M4 state machine runs here in host software. Once the
// exchange completes (M4 received), the negotiated parameters are handed to the
// MK8000 UCI Host SDK (uh_sess_aliro_init / uh_sess_start) to program and start
// the radio.
//
// This module is a faithful port of the cherry `aliro_uwb_adapter` protocol
// layer, with the cherry-specific backend (cherry_ccc_*) removed. It stores the
// negotiated values in a backend-neutral struct so the caller can map them onto
// uh_aliro_params_t.

#include "uwb.h" // Aliro::Uwb namespace, ProtocolVersion, CryptoTypes::Ursk

#include <cstddef>
#include <cstdint>

namespace Aliro::Uwb {

class AliroProtocol {
public:
	// Maximum size of a built/received Aliro BLE message (header + attributes).
	static constexpr size_t kMaxMessageLen = 128;
	// Maximum number of device-capability list entries we snapshot.
	static constexpr size_t kMaxCapsList = 8;

	// Snapshot of the local device capabilities needed to build M1/M3 and to
	// negotiate M2. Deep-copied from the UCI SDK's uci_dev_caps_t at the time
	// UH_CORE_GET_CAPS_INFO fires (the SDK's caps pointers are only valid inside
	// that callback, so the protocol layer keeps its own copy).
	struct DeviceCaps {
		bool valid{false};
		// M1: advertised config identifiers / pulse-shape combos / channels.
		uint16_t configIds[kMaxCapsList]{};
		size_t configIdCount{0};
		uint8_t pulseShapeCombos[kMaxCapsList]{};
		size_t pulseShapeComboCount{0};
		uint8_t channelBitmask{0};     // b0=ch5, b1=ch9
		// M2 negotiation / M3.
		uint8_t slotBitmask{0};        // b0=3,b1=4,b2=6,b3=8,b4=9,b5=12,b6=24 chaps
		uint32_t syncCodeIndexBitmask{0}; // b0=CI 1 .. b31=CI 32
		uint8_t hoppingConfigBitmask{0};  // b0=AES,b1=DEFAULT,b2=ADAPTIVE,b3=CONTINUOUS,b4=NO_HOP
		uint8_t minRanMultiplier{0};
		uint8_t macModes{0};           // b0=1 active RR, b1=2 active RR
	};

	// Protocol state machine. Mirrors aliro_uwb_session_state in the reference.
	enum class State : uint8_t {
		Created,        // configured, nothing sent
		M1Sent,         // M1 transmitted, awaiting M2
		M3Sent,         // M3 transmitted, awaiting M4
		Ranging,        // M4 received, radio programmed/started
		SuspendReqSent, // suspend request sent, awaiting response
		Suspended,      // ranging suspended
		ResumeReqSent,  // resume request sent, awaiting response
	};

	// Parameters negotiated across M1..M4, sufficient to fill uh_aliro_params_t.
	struct Negotiated {
		uint32_t sessionId{0};
		uint16_t configId{0};        // CONFIG_ID (M2) -> uh cfg_id
		uint8_t pulseShapeCombo{0};  // PULSE_SHAPE (M2) -> uh ps_combo
		uint8_t channel{9};          // decoded from CHANNEL_BITMASK (M2): 5 or 9
		uint8_t ranMultiplier{0};    // RAN_MULT selected (M2)
		uint16_t rangingDurationMs{0}; // 96 * ranMultiplier (M2) -> uh rng_dur
		uint8_t chapsPerSlot{0};     // decoded from SLOT_BITMASK (M2)
		uint16_t slotDurationRstu{0}; // 400 * chapsPerSlot (M2) -> uh slot_dur
		uint32_t syncCodeBitmask{0}; // SYNC_CODE_BITMASK sent in M3 (caps)
		uint8_t hoppingMode{0};      // decoded from HOPPING_BITMASK (M2) -> uh hop_mode
		uint8_t hoppingConfigBitmask{0}; // negotiated, sent in M3 (CCC wire format)
		uint8_t slotsPerRound{12};   // SLOTS_PER_ROUND (M3 default) -> uh slots_per_rr
		uint8_t macMode{0};          // MAC_MODE (M3) -> uh mac_mode
		uint8_t syncCodeIndex{0};    // SYNC_CODE_INDEX (M4) -> uh ci
		uint32_t stsIndex0{0};       // STS_INDEX0 (M4) -> uh sts_idx
		uint64_t uwbTimeUs{0};       // UWB_TIME0 (M4), post compute_initiation_time -> uh initiation_time
		uint32_t hopModeKey{0};      // HOP_MODE_KEY (M4, 4 bytes) -> uh hop_mode_key
		bool hopModeKeyValid{false};
	};

	// Outcome of handling one incoming BLE message.
	struct Result {
		int status{0};              // 0 = ok, negative errno on failure
		bool hasResponse{false};    // response[0..responseLen) must be transmitted
		size_t responseLen{0};
		uint8_t response[kMaxMessageLen]{};
		bool rangingReady{false};   // M4 done: caller programs + starts the radio
		bool stateChanged{false};
		State state{State::Created};
	};

	// Reset to the Created state and clear all negotiated data.
	void Reset();

	// Provide the local device capabilities snapshot (from uh_core_get_caps_info).
	// Shared across sessions; may be called before or after Configure().
	void SetCaps(const DeviceCaps &caps) { mCaps = caps; }
	bool HasCaps() const { return mCaps.valid; }

	// Store session id / URSK / protocol version (from ConfigureRangingSession).
	void Configure(uint32_t sessionId, const CryptoTypes::Ursk &ursk, ProtocolVersion version);

	// Build and record M1 (from InitiateRangingSession). Writes into out, returns
	// the number of bytes written (0 on error). Transitions Created -> M1Sent.
	size_t BuildM1(uint8_t *out, size_t cap);

	// Handle an incoming Aliro BLE message (M2, M4, suspend/resume response).
	Result HandleMessage(const uint8_t *data, size_t length);

	// Build a suspend / resume request. Returns bytes written (0 on error).
	size_t BuildSuspendRequest(uint8_t *out, size_t cap);
	size_t BuildResumeRequest(uint8_t *out, size_t cap);

	State GetState() const { return mState; }
	const Negotiated &Params() const { return mParams; }
	const CryptoTypes::Ursk &GetUrsk() const { return mUrsk; }
	ProtocolVersion GetVersion() const { return mVersion; }

private:
	// M2 -> build M3 (M1Sent guarded). Fills result.response.
	int HandleM2(const uint8_t *attrs, size_t attrsLen, Result &result);
	// M4 -> negotiate complete, signal rangingReady.
	int HandleM4(const uint8_t *attrs, size_t attrsLen, Result &result);
	// Suspend/Resume responses: check STATUS, update state/timing.
	int HandleSuspendResponse(const uint8_t *attrs, size_t attrsLen, Result &result);
	int HandleResumeResponse(const uint8_t *attrs, size_t attrsLen, Result &result);
	// Suspend/Resume requests (peer-initiated): validate, build response.
	int HandleSuspendRequest(const uint8_t *attrs, size_t attrsLen, Result &result);
	int HandleResumeRequest(const uint8_t *attrs, size_t attrsLen, Result &result);

	State mState{State::Created};
	Negotiated mParams{};
	DeviceCaps mCaps{};
	CryptoTypes::Ursk mUrsk{};
	ProtocolVersion mVersion{0};
	int64_t mTimeOffsetUs{0};
	bool mConfigured{false};
};

} // namespace Aliro::Uwb
