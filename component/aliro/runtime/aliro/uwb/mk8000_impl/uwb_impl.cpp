/*
 * Copyright (c) 2025 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

// Include Zephyr headers first (before extern "C")
#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <cstring>
#include <errno.h>

// Include UCI Host SDK headers with C linkage
extern "C" {
#include "uh_defs.h"
#include "types_core.h"
#include "types_sess_ctrl.h"
#include "types_sess_cfg.h"
#include "easy_intf.h"
#include "raw_intf.h"
#include "uh_port.h"
}

#include "uwb_impl.h"

LOG_MODULE_REGISTER(uwb_mk8000, CONFIG_DOOR_LOCK_ALIRO_UWB_LOG_LEVEL);

// Forward declare the namespace to access UltraWideBandImpl
namespace Aliro::Uwb {
class UltraWideBandImpl;
}

extern void uh_worker_start(void);
extern void uh_worker_stop(void);

// ============================================================================
// C Callback Wrappers (must be outside namespace for LOG macros)
// ============================================================================

void uh_general_cb(uwbs_t *uwbs, uh_cb_evt_t const *evt)
{
	(void)uwbs;
	Aliro::Uwb::UltraWideBandImpl::HandleGeneralCallback(const_cast<void *>(static_cast<void const *>(evt)));
}

void aliro_sess_cb(uwbs_t *uwbs, uint32_t s_id, uint32_t handle, uh_cb_evt_t const *evt)
{
	(void)uwbs;
	Aliro::Uwb::UltraWideBandImpl::HandleSessionCallback(s_id, handle, const_cast<void *>(static_cast<void const *>(evt)));
}

namespace Aliro::Uwb {

// ============================================================================
// Helper Functions
// ============================================================================

static int MapUciErrorToErrno(int32_t uciErr)
{
	switch (uciErr) {
	case UEC_SUCCESS:
		return 0;
	case UEC_OUT_OF_MEMORY:
		return -ENOMEM;
	case UEC_PARAM_INVALID:
		return -EINVAL;
	case UEC_UWBS_NOT_FOUND:
	case UEC_SESS_NOT_FOUND:
		return -ENOENT;
	case UEC_UWBS_STATE_ERR:
	case UEC_SESS_STATE_ERR:
		return -EINVAL;
	default:
		return -EIO;
	}
}

static bool HostSessionExists(uwbs_t *uwbs, uint32_t handle, uint32_t expectedSessionId = 0)
{
	if ((uwbs == nullptr) || (handle == 0)) {
		return false;
	}

	uint32_t resolvedSessionId = 0;
	int32_t ret = uh_sess_handle_to_id(uwbs, handle, &resolvedSessionId);
	if (ret != 1) {
		return false;
	}

	return (expectedSessionId == 0) || (resolvedSessionId == expectedSessionId);
}

// The UCI SDK models Aliro measurements as members of an anonymous union.
// In C++ those nested struct tags are not visible as plain `struct aliro_*`,
// so derive the concrete member types from uci_meas_t instead.
using AliroControllerMeasurement = decltype(((uci_meas_t *)nullptr)->aliro_cntrlr);
using AliroControleeMeasurement = decltype(((uci_meas_t *)nullptr)->aliro_cntrlee);

// ============================================================================
// UltraWideBandImpl Class Implementation
// ============================================================================

int UltraWideBandImpl::_Init(const Callbacks &callbacks)
{
	LOG_INF("Initializing MK8000 UWB");

	if (mInitialized) {
		LOG_WRN("Already initialized");
		return 0;
	}

	// Store callbacks
	mCallbacks = callbacks;

	// Create UCI Host UWBS instance
	// Parameters: bus_id=0, uwbs_id=0, general_callback
	mUwbs = uh_create_uwbs(0, 0, uh_general_cb);
	if (!mUwbs) {
		LOG_ERR("Failed to create UWBS instance");
		return -ENOMEM;
	}

	// Open UCI interface (UART) - returns void
	uh_intf_open(0);

	// Start the worker that drives uh_easy_loop().
	uh_worker_start();

	// Get device information
	int32_t ret = uh_core_get_dev_info(mUwbs);
	if (ret != UEC_SUCCESS) {
		LOG_ERR("Failed to get device info: %d", ret);
		// Not fatal, continue
	}
	// Get capo info
    ret = uh_core_get_caps_info(mUwbs);
	if (ret != UEC_SUCCESS) {
		LOG_ERR("Failed to get caps info: %d", ret);
		// Not fatal, continue
	}

	mInitialized = true;
	LOG_INF("MK8000 UWB initialized successfully");

	return 0;
}

int UltraWideBandImpl::_Deinit()
{
	LOG_INF("Deinitializing MK8000 UWB");

	if (!mInitialized) {
		return 0;
	}

	// Terminate active/stale session if any.
	if (mSession.active || (mSession.sessionHandle != 0)) {
		(void)_TerminateRangingSession(mSession.sessionContext);
		mSession = {};
	}

	// Close UCI interface
	uh_worker_stop();
	uh_intf_close(0);

	// Note: UCI Host SDK v4.0.0_r2 doesn't provide uh_destroy_uwbs()
	// The UWBS instance lifecycle is managed by the SDK
	mUwbs = nullptr;
	mInitialized = false;

	LOG_INF("MK8000 UWB deinitialized");
	return 0;
}

void UltraWideBandImpl::_BleTimeSync()
{
	LOG_DBG("BLE time sync");
	// MK8000 doesn't require explicit BLE time sync
	// Time synchronization is handled internally by the module
}

int UltraWideBandImpl::_HandleBleMessage(const uint8_t *data, size_t length,
					 SessionContextHandle sessionContext)
{
	LOG_DBG("Handle BLE message: length=%zu", length);

	if (!mInitialized || !mUwbs) {
		LOG_ERR("Not initialized");
		return -EINVAL;
	}

	if (!data || length == 0) {
		LOG_ERR("Invalid message");
		return -EINVAL;
	}

	// Check if this is for our active session
	if (!mSession.active ||
	    mSession.sessionContext.GetRaw() != sessionContext.GetRaw()) {
		LOG_ERR("Session not found or not active");
		return -ENOENT;
	}

	LOG_HEXDUMP_INF(data, length, " >>>>> BLE message");

	// Message framing: [protocol(1)][message_id(1)][payload_len(2, BE)].
	if (length < 4) {
		LOG_WRN("BLE message too short: %zu", length);
		return 0;
	}
	const uint8_t protocol = data[0];
	const uint8_t messageId = data[1];

	// The aliro_stack signals "begin UWB ranging" with a Notification-protocol
	// InitiateRangingSession (protocol 2, id 1). That is our cue to build and send
	// M1 — it is NOT a ranging-service (protocol 1) message, so it must not be fed
	// to proto.HandleMessage (which only understands the M2/M4 responses).
	constexpr uint8_t kProtoUwbRangingService = 1;
	constexpr uint8_t kProtoNotification = 2;
	constexpr uint8_t kNotifyInitiateRanging = 1;

	if (protocol == kProtoNotification) {
		if (messageId == kNotifyInitiateRanging) {
			LOG_INF("InitiateRangingSession received; sending M1");
			return _InitiateRangingSession(sessionContext);
		}
		LOG_INF("Notification id=%u ignored", messageId);
		return 0;
	}

	if (protocol != kProtoUwbRangingService) {
		// Supplementary/third-party/AP frames are not part of the M1..M4 exchange.
		// Ignore them; returning an error would make aliro_stack abort the session.
		LOG_INF("Non-ranging message protocol=%u ignored", protocol);
		return 0;
	}

	// Protocol 1 = UWB_RANGING_SERVICE → M2/M4 responses drive the state machine.
	AliroProtocol::Result result = mSession.proto.HandleMessage(data, length);
	if (result.status != 0) {
		LOG_ERR("Protocol rejected message: %d", result.status);
		return result.status;
	}

	// Transmit any protocol response (e.g. M3 in reply to M2).
	if (result.hasResponse && result.responseLen > 0) {
		LOG_HEXDUMP_INF(result.response, result.responseLen, " <<<<< BLE response");
		if (mCallbacks.mBleMessageTransmit) {
			mCallbacks.mBleMessageTransmit(sessionContext, result.response,
						       result.responseLen);
		}
	}

	// M4 received → app-layer negotiation complete. Now (and only now) do we have
	// the negotiated STS index / sync-code index / hop-mode key / initiation time,
	// so program the UCI radio from those parameters and let it auto-start on IDLE.
	if (result.rangingReady) {
		LOG_INF("Ranging negotiation complete (M4); programming radio from negotiated params");
		int perr = ProgramRadioFromNegotiation();
		if (perr != 0) {
			LOG_ERR("ProgramRadioFromNegotiation failed: %d", perr);
			return perr;
		}
	}

	return 0;
}

int UltraWideBandImpl::ProgramRadioFromNegotiation()
{
	const AliroProtocol::Negotiated &p = mSession.proto.Params();
	const CryptoTypes::Ursk &ursk = mSession.proto.GetUrsk();

	LOG_INF("Programming radio: cfg=%u ps=%u ch=%u rng_dur=%u slot_dur=%u hop=%u ci=%u",
		p.configId, p.pulseShapeCombo, p.channel, p.rangingDurationMs, p.slotDurationRstu,
		p.hoppingMode, p.syncCodeIndex);

	// Start from SDK defaults, then apply the negotiated + fixed-local parameters.
	uh_aliro_params_t params = {};
	uh_set_aliro_params_to_def(&params);

	// Fixed local configuration (not negotiated over BLE).
	params.dev_type = static_cast<uci_dev_type_e>(DEV_TYPE_CCC_CONTROLEE);
	params.priority = 100;
	params.no_of_cntrlee = 1;
	params.near_prox = 0;
	params.far_prox = 20000; // 20 m in cm
	params.resp_slot_idx = 0;
	params.sess_info_ntf = static_cast<uci_sess_info_ntf_cfg_e>(SESS_INFO_NTF_ENABLE);
	params.ursk_ttl = 720; // URSK_TTL is in minutes, max 12 h (720). 2400 was out of range -> module rejected SET_APP_CONFIG (cfg 0xA6, err 0x05).
	params.resp_part_cfg = OPS_ENABLE;
	params.final_data2_flag = 0;
	params.aoa_req = 0;
	params.max_rr_retry = 0;

	// Negotiated over M1..M4.
	params.cfg_id = p.configId;
	params.ps_combo = static_cast<uci_ccc_ps_combo_e>(p.pulseShapeCombo);
	params.channel = static_cast<uci_channel_e>((p.channel == 5) ? UWB_CHANNEL_5 : UWB_CHANNEL_9);
	params.rng_dur = p.rangingDurationMs;
	params.slot_dur = p.slotDurationRstu;
	params.slots_per_rr = p.slotsPerRound;
	params.mac_mode = (p.macMode == 0) ? MAC_MODE_ONE_ACTIVE_ROUND
					   : MAC_MODE_TWO_ACTIVE_ROUNDS_TWO_OFFSET;
	params.hop_mode = static_cast<uci_hop_mode_e>(p.hoppingMode);
	params.sts_idx = p.stsIndex0;
	params.initiation_time = p.uwbTimeUs;
	params.hop_mode_key = p.hopModeKey;
	params.ci = static_cast<uci_pa_ci_e>(p.syncCodeIndex);
	params.rng_proto_ver = 0x0100;

	// Session key (URSK) — std::array<uint8_t, 32>.
	static_assert(sizeof(ursk) == 32, "URSK must be 32 bytes");
	params.sess_key = reinterpret_cast<const uint8_t(*)[32]>(ursk.data());

      // ---- Full dump of every uh_aliro_params_t member about to be handed to uh_sess_aliro_init ----
    LOG_INF("===== uh_sess_aliro_init params (all members) =====");
    LOG_INF("  dev_type          = %u", (unsigned)params.dev_type);
    LOG_INF("  priority          = %u", params.priority);
    LOG_INF("  no_of_cntrlee     = %u", params.no_of_cntrlee);
    LOG_INF("  hop_mode          = %u", (unsigned)params.hop_mode);
    LOG_INF("  hop_mode_key      = 0x%08x", params.hop_mode_key);
    LOG_INF("  slot_dur          = %u", params.slot_dur);
    LOG_INF("  rng_dur           = %u", params.rng_dur);
    LOG_INF("  slots_per_rr      = %u", params.slots_per_rr);
    LOG_INF("  max_rr_retry      = %u", params.max_rr_retry);
    LOG_INF("  sts_idx           = 0x%08x (%u)", params.sts_idx, params.sts_idx);
    LOG_INF("  sess_key          = %s", (params.sess_key != NULL) ? "set" : "NULL");
    LOG_INF("  near_prox         = %u", params.near_prox);
    LOG_INF("  far_prox          = %u", params.far_prox);
    LOG_INF("  resp_slot_idx     = %u", params.resp_slot_idx);
    LOG_INF("  rng_proto_ver     = 0x%04x", params.rng_proto_ver);
    LOG_INF("  max_meas          = %u", params.max_meas);
    LOG_INF("  sess_info_ntf     = %u", (unsigned)params.sess_info_ntf);
    LOG_INF("  ps_combo          = %u", (unsigned)params.ps_combo);
    LOG_INF("  ursk_ttl          = %u", params.ursk_ttl);
    LOG_INF("  resp_part_cfg     = %u", params.resp_part_cfg);
    LOG_INF("  final_data2_flag  = %u", params.final_data2_flag);
    LOG_INF("  initiation_time   = %llu (0x%llx)", (unsigned long long)params.initiation_time,
        (unsigned long long)params.initiation_time);
    LOG_INF("  aoa_req           = %u", params.aoa_req);
    LOG_INF("  mac_mode          = %u", params.mac_mode);
    LOG_INF("  channel           = %u", (unsigned)params.channel);
    LOG_INF("  ci                = %u", (unsigned)params.ci);
    LOG_INF("  cfg_id            = 0x%04x (%u)", params.cfg_id, params.cfg_id);
    if (params.sess_key != NULL) {
        LOG_HEXDUMP_INF((const uint8_t *)params.sess_key, 32, "  sess_key bytes:");
    }

	int32_t ret = uh_sess_aliro_init(mUwbs, mSession.sessionId, &params, aliro_sess_cb);
	if (ret != UEC_SUCCESS) {
		LOG_ERR("uh_sess_aliro_init failed: %d", ret);
		return MapUciErrorToErrno(ret);
	}

	// The session handle arrives asynchronously (UH_SESS_INIT). Once the module
	// reaches IDLE, the status-NTF handler starts ranging (autoStart).
	mSession.autoStart = true;
	mSession.state = RangingSessionState::Initialized;
	LOG_INF("Aliro session init issued; will auto-start on IDLE: id=%u", mSession.sessionId);

	return 0;
}

int UltraWideBandImpl::_ConfigureRangingSession(SessionIdentifier sessionId,
						const CryptoTypes::Ursk &ursk,
						ProtocolVersion protocolVersion,
						SessionContextHandle sessionContextHandle)
{
	LOG_INF("Configuring ranging session: id=%u, proto_ver=0x%04x", sessionId,
		protocolVersion);
	LOG_HEXDUMP_INF(ursk.data(), 32, "URSK:");

	if (!mInitialized || !mUwbs) {
		LOG_ERR("Not initialized");
		return -EINVAL;
	}

	// Check if session already exists
	if (mSession.active) {
		LOG_WRN("Session already active, destroying old session");
		_TerminateRangingSession(mSession.sessionContext);
	}

	// Reset and configure the protocol instance (stores sessionId/URSK/version).
	// The M1..M4 BLE exchange is an app-layer handshake handled via
	// _InitiateRangingSession + _HandleBleMessage; it does NOT drive uh_sess_aliro_init.
	mSession.proto.Reset();
	mSession.proto.Configure(sessionId, ursk, protocolVersion);
	if (mDeviceCaps.valid) {
		mSession.proto.SetCaps(mDeviceCaps);
	}

	// Store session context
	mSession.sessionId = sessionId;
	mSession.sessionHandle = 0;  // filled asynchronously by UH_SESS_INIT callback
	mSession.sessionContext = sessionContextHandle;
	mSession.state = RangingSessionState::Initialized;
	mSession.active = true;
	mSession.autoStart = false;

	// NOTE: the UCI radio is intentionally NOT initialized here. On the MK8000,
	// uh_sess_aliro_init packs SESSION_INIT + the full Aliro app-config in one
	// shot, so it needs the negotiated STS index / sync-code index / hop-mode key
	// / initiation time. None of those exist until M4. Programming the radio now
	// with placeholder values leaves the controller and controlee on mismatched
	// STS + timing, so the UWB PHY never synchronises and no ranging measurement
	// is ever produced (the peer then times out / suspends).
	//
	// Instead the radio is programmed + started from the negotiated parameters
	// once M4 arrives (ProgramRadioFromNegotiation, driven by _HandleBleMessage).
	// Building M1..M4 is pure host software and does not need the UCI handle, so
	// the exchange can proceed before the session is initialized.

	LOG_INF("Ranging session configured (radio programmed after M4): id=%u", sessionId);

	// Notify state change
	if (mCallbacks.mRangingSessionStateChanged) {
		mCallbacks.mRangingSessionStateChanged(sessionContextHandle,
						       RangingSessionState::Initialized);
	}

	return 0;
}

int UltraWideBandImpl::_InitiateRangingSession(SessionContextHandle sessionContext)
{
	LOG_INF("Initiating ranging session (building M1)");

	if (!mInitialized || !mUwbs) {
		LOG_ERR("Not initialized");
		return -EINVAL;
	}

	// Check if session exists
	if (!mSession.active ||
	    mSession.sessionContext.GetRaw() != sessionContext.GetRaw()) {
		LOG_ERR("Session not found");
		return -ENOENT;
	}

	if (mSession.state != RangingSessionState::Initialized) {
		LOG_ERR("Session not in initialized state: %d",
			static_cast<int>(mSession.state));
		return -EINVAL;
	}

	if (!mSession.proto.HasCaps()) {
		LOG_ERR("Device capabilities not yet available; cannot build M1");
		return -EAGAIN;
	}

	// Build M1 from the configured session + device caps, then transmit over BLE.
	// The radio is NOT programmed here — that happens after M4 (see _HandleBleMessage).
	uint8_t m1[AliroProtocol::kMaxMessageLen];
	size_t m1Len = mSession.proto.BuildM1(m1, sizeof(m1));
	if (m1Len == 0) {
		LOG_ERR("Failed to build M1");
		return -EINVAL;
	}

	LOG_HEXDUMP_INF(m1, m1Len, " <<<<< BLE M1");
	if (mCallbacks.mBleMessageTransmit) {
		mCallbacks.mBleMessageTransmit(sessionContext, m1, m1Len);
	}

	LOG_INF("M1 sent, awaiting M2: id=%u", mSession.sessionId);
	return 0;
}

int UltraWideBandImpl::_TerminateRangingSession(SessionContextHandle sessionContext)
{
	LOG_INF("----------Terminating ranging session");

	if (!mInitialized || !mUwbs) {
		LOG_ERR("Not initialized");
		return -EINVAL;
	}

	// Treat repeated cleanup as success. This path is hit when BLE tears down
	// after UWB has already moved the session to DEINIT/removed it internally.
	if (!mSession.active && (mSession.sessionHandle == 0)) {
		LOG_INF("No UWB session left to terminate");
		return 0;
	}

	if (mSession.sessionContext.GetRaw() != sessionContext.GetRaw()) {
		if (!HostSessionExists(mUwbs, mSession.sessionHandle, mSession.sessionId)) {
			LOG_WRN("Ignoring stale terminate request for already-removed session");
			mSession = {};
			return 0;
		}

		LOG_ERR("Session not found");
		return -ENOENT;
	}

	uint32_t handle = mSession.sessionHandle;
	uint32_t sid = mSession.sessionId;

	if (!HostSessionExists(mUwbs, handle, sid)) {
		LOG_WRN("Host session already removed: id=%u handle=%u", sid, handle);
		mSession = {};
		return 0;
	}

	// Deinit directly — the module internally stops ranging before destroying
	// the session, so a separate uh_sess_stop is unnecessary.
	int32_t ret = uh_sess_deinit(mUwbs, handle);
	if (ret != UEC_SUCCESS) {
		LOG_ERR("Failed to deinit session: %d", ret);
	}

	// Poll until the SDK's free_sess() removes the session from its internal
	// list (triggered by SESSION_STATUS_NTF with state=DEINIT). The worker
	// thread drives uh_easy_loop() and processes the UART response while we
	// yield here with k_msleep.
	for (int i = 0; i < 50; i++) {
		if (!HostSessionExists(mUwbs, handle, sid)) {
			break;
		}
		k_msleep(10);
	}

	if (HostSessionExists(mUwbs, handle, sid)) {
		LOG_WRN("Session %u still exists after 500ms deinit wait", sid);
	}

	LOG_INF("Ranging session terminated: id=%u", sid);

	if (mCallbacks.mRangingSessionStateChanged) {
		mCallbacks.mRangingSessionStateChanged(sessionContext,
						       RangingSessionState::Uninitialized);
	}

	mSession = {};

	return 0;
}

int UltraWideBandImpl::_SuspendRangingSession(SessionContextHandle sessionContext)
{
	LOG_INF("Suspending ranging session");

	if (!mInitialized || !mUwbs) {
		LOG_ERR("Not initialized");
		return -EINVAL;
	}

	// Check if session exists
	if (!mSession.active ||
	    mSession.sessionContext.GetRaw() != sessionContext.GetRaw()) {
		LOG_ERR("Session not found");
		return -ENOENT;
	}

	if (mSession.state != RangingSessionState::Ranging) {
		LOG_WRN("Session not ranging: %d", static_cast<int>(mSession.state));
		return -EINVAL;
	}

	// Build and transmit the Aliro SUSPEND_REQUEST (proto → SuspendReqSent).
	uint8_t msg[AliroProtocol::kMaxMessageLen];
	size_t msgLen = mSession.proto.BuildSuspendRequest(msg, sizeof(msg));
	if (msgLen == 0) {
		LOG_ERR("Failed to build SUSPEND_REQUEST");
		return -EINVAL;
	}
	LOG_HEXDUMP_INF(msg, msgLen, " <<<<< BLE SUSPEND_REQUEST");
	if (mCallbacks.mBleMessageTransmit) {
		mCallbacks.mBleMessageTransmit(sessionContext, msg, msgLen);
	}

	// Stop ranging (but don't deinitialize) so the session can be resumed later.
	int32_t ret = uh_sess_stop(mUwbs, mSession.sessionHandle);
	if (ret != UEC_SUCCESS) {
		LOG_ERR("Failed to stop session: %d", ret);
		return MapUciErrorToErrno(ret);
	}

	mSession.state = RangingSessionState::Initialized;
	LOG_INF("Ranging session suspended: id=%u", mSession.sessionId);

	// Notify state change
	if (mCallbacks.mRangingSessionStateChanged) {
		mCallbacks.mRangingSessionStateChanged(sessionContext,
						       RangingSessionState::Initialized);
	}

	return 0;
}

int UltraWideBandImpl::_ResumeRangingSession(SessionContextHandle sessionContext)
{
	LOG_INF("Resuming ranging session");

	if (!mInitialized || !mUwbs) {
		LOG_ERR("Not initialized");
		return -EINVAL;
	}

	// Check if session exists
	if (!mSession.active ||
	    mSession.sessionContext.GetRaw() != sessionContext.GetRaw()) {
		LOG_ERR("Session not found");
		return -ENOENT;
	}

	if (mSession.state != RangingSessionState::Initialized) {
		LOG_ERR("Session not in initialized state: %d",
			static_cast<int>(mSession.state));
		return -EINVAL;
	}

	// Build and transmit the Aliro RESUME_REQUEST (proto → ResumeReqSent).
	uint8_t msg[AliroProtocol::kMaxMessageLen];
	size_t msgLen = mSession.proto.BuildResumeRequest(msg, sizeof(msg));
	if (msgLen == 0) {
		LOG_ERR("Failed to build RESUME_REQUEST");
		return -EINVAL;
	}
	LOG_HEXDUMP_INF(msg, msgLen, " <<<<< BLE RESUME_REQUEST");
	if (mCallbacks.mBleMessageTransmit) {
		mCallbacks.mBleMessageTransmit(sessionContext, msg, msgLen);
	}

	// Restart ranging (response handling will update params if needed).
	int32_t ret = uh_sess_start(mUwbs, mSession.sessionHandle);
	if (ret != UEC_SUCCESS) {
		LOG_ERR("Failed to start session: %d", ret);
		return MapUciErrorToErrno(ret);
	}

	mSession.state = RangingSessionState::Ranging;
	LOG_INF("Ranging session resumed: id=%u", mSession.sessionId);

	// Notify state change
	if (mCallbacks.mRangingSessionStateChanged) {
		mCallbacks.mRangingSessionStateChanged(sessionContext,
						       RangingSessionState::Ranging);
	}

	return 0;
}

const char *UltraWideBandImpl::_GetFirmwareVersion()
{
	return mFwVersion;
}

bool UltraWideBandImpl::_IsInitialized()
{
	return mInitialized;
}

} // namespace Aliro::Uwb

// ============================================================================
// Callback Functions (outside namespace to use LOG macros)
// ============================================================================
void uh_print_out_caps_info(uci_dev_caps_t const *caps_info)
{
    LOG_INF("\tcaps items:[%u]\r", caps_info->num);
    LOG_INF("\tmax_msg_size:[%u]\r", caps_info->max_msg_size);
    LOG_INF("\tmax_pld_size:[%u]\r", caps_info->max_pkt_size);
    LOG_INF("\tphy_lower_range[0x%04X], phy_higher_range:[0x%04X]\r", caps_info->phy_ver_range[0], caps_info->phy_ver_range[1]);
    LOG_INF("\tmac_lower_range[0x%04X], mac_higher_range:[0x%04X]\r", caps_info->mac_ver_range[0], caps_info->mac_ver_range[1]);

    LOG_INF("\tdev_types:[0x%02X]\r", caps_info->dev_types);
    LOG_INF("\tdev_roles:[0x%04X]\r", caps_info->dev_roles);
    LOG_INF("\tranging_round_usage:[0x%04X]\r", caps_info->rr_usage);
    LOG_INF("\tsts_cfg:[0x%02X]\r", caps_info->sts_cfg);
    LOG_INF("\tmulti_node_mode:[0x%02X]\r", caps_info->multi_node_mode);
    LOG_INF("\tranging_time_struct:[0x%02X]\r", caps_info->rng_time_struct);
    LOG_INF("\tsche_mode:[0x%02X]\r", caps_info->sche_mode);
    LOG_INF("\thopping_mode:[0x%02X]\r", caps_info->hop_mode);
    LOG_INF("\tblock_striding:[0x%02X]\r", caps_info->block_striding);
    LOG_INF("\tuwb_init_time:[0x%02X]\r", caps_info->uwb_init_time);

    LOG_INF("\tchannels:[0x%02X]\r", caps_info->channels);
    LOG_INF("\trframe_cfg:[0x%02X]\r", caps_info->rframe_cfg);
    LOG_INF("\tcc_cstrs_len:[0x%02X]\r", caps_info->cc_cstrs_len);
    LOG_INF("\tbprf_param_sets:[0x%02X]\r", caps_info->bprf_param_sets);
    LOG_INF("\thprf_param_sets:[0x%02X 0x%02X 0x%02X 0x%02X 0x%02X]\r",
        caps_info->hprf_param_sets[0],
        caps_info->hprf_param_sets[1],
        caps_info->hprf_param_sets[2],
        caps_info->hprf_param_sets[3],
        caps_info->hprf_param_sets[4]);

    LOG_INF("\taoa_supt:[0x%02X]\r", caps_info->aoa_supt);
    LOG_INF("\text_mac_addr:[0x%02X]\r", caps_info->ext_mac_addr);
    LOG_INF("\tsusp_ranging_supt:[0x%02X]\r", caps_info->susp_rng_supt);
    LOG_INF("\tsess_key_len:[0x%02X]\r", caps_info->sess_key_len);
    LOG_INF("\tdt_anch_max_active_rr:[0x%02X]\r", caps_info->dt_anch_max_active_rr);
    LOG_INF("\tdt_tag_max_active_rr:[0x%02X]\r", caps_info->dt_tag_max_active_rr);
    LOG_INF("\tdt_tag_block_skipping:[0x%02X]\r", caps_info->dt_tag_block_skipping);
    LOG_INF("\tpsdu_len_supt:[0x%02X]\r", caps_info->psdu_len_supt);
    LOG_INF("\tlink layer capabilities:[0x%04X]\r", caps_info->ll_caps);
    LOG_INF("\tbypass logical link mode:[0x%02X]\r", caps_info->bypass_llm);
    LOG_INF("\tMin slot duration:[%u]\r", caps_info->min_slot_dur);
    LOG_INF("\tFiRa LL Version:[0x%02X]\r", caps_info->fira_ll_ver);

    LOG_INF("\tccc_slot_bitmask:[0x%02X]\r", caps_info->ccc_slot_bitmask);
    LOG_INF("\tccc_ci_bitmask:[0x%02X]\r", caps_info->ccc_ci_bitmask);
    LOG_INF("\tccc_hopping_cfg_bitmask:[0x%02X]\r", caps_info->ccc_hop_cfg_bitmask);
    LOG_INF("\tccc_channel_bitmask:[0x%02X]\r", caps_info->ccc_channel_bitmask);

    LOG_INF("\tccc_supt_prot_ver_items:[%u]\r", caps_info->ccc_supt_prot_ver_items);
    for (int32_t i = 0; i < caps_info->ccc_supt_prot_ver_items; i++)
    {
        LOG_INF("\t\tccc_supt_prot_ver:[0x%04X]\r", uint16_decode_le(caps_info->ccc_supt_prot_ver[i]));
    }

    LOG_INF("\tccc_supt_cfg_id_items:[%u]\r", caps_info->ccc_supt_cfg_id_items);
    for (int32_t i = 0; i < caps_info->ccc_supt_cfg_id_items; i++)
    {
        LOG_INF("\t\tccc_supt_cfg_id:[0x%04X]\r", uint16_decode_le(caps_info->ccc_supt_cfg_id[i]));
    }

    LOG_INF("\tccc_supt_ps_combo_items:[%u]\r", caps_info->ccc_supt_ps_combo_items);
    for (int32_t i = 0; i < caps_info->ccc_supt_ps_combo_items; i++)
    {
        LOG_INF("\t\tccc_supt_ps_combo:[0x%02X]\r", caps_info->ccc_supt_ps_combo[i]);
    }

    LOG_INF("\tccc_min_ran_mult:[%u]\r", caps_info->ccc_min_ran_mult);

    LOG_INF("\taliro_supt_mac_modes:[0x%02X]\r", caps_info->aliro_supt_mac_modes);
    LOG_INF("\taliro_supt_prot_ver_items:[%u]\r", caps_info->aliro_supt_prot_ver_items);
    for (int32_t i = 0; i < caps_info->aliro_supt_prot_ver_items; i++)
    {
        LOG_INF("\t\taliro_supt_prot_ver:[0x%04X]\r", uint16_decode_le(caps_info->aliro_supt_prot_ver[i]));
    }
}

void uh_print_out_tlv_info(uci_param_tlv_t *tlv)
{
    if (tlv->len == 1)
    {
        LOG_INF("\ttag:[0x%02X] len:[%u] val:[0x%02X]\r", tlv->tag, tlv->len, *tlv->value);
    }
    else if (tlv->len == 2)
    {
        LOG_INF("\ttag:[0x%02X] len:[%u] val:[0x%04X]\r", tlv->tag, tlv->len, uint16_decode_le(tlv->value));
    }
    else if (tlv->len == 4)
    {
        LOG_INF("\ttag:[0x%02X] len:[%u] val:[0x%08X]\r", tlv->tag, tlv->len, uint32_decode_le(tlv->value));
    }
    else // if ((tlv->len == 0) || (tlv->len > 4))
    {
        LOG_INF("\ttag:[0x%02X] len:[%u] val:[ ", tlv->tag, tlv->len);
        for (int32_t i = 0; i < tlv->len; i++)
        {
            LOG_INF("0x%02X ", tlv->value[i]);
        }
        LOG_INF("]\r");
    }
}


void Aliro::Uwb::UltraWideBandImpl::HandleGeneralCallback(void *evt_ptr)
{
	uh_cb_evt_t const *evt = static_cast<uh_cb_evt_t const *>(evt_ptr);
	if (!evt) {
		LOG_ERR("General callback: null event");
		return;
	}

	LOG_INF(" >>> UWB >>> General callback: whoami=0x%x, status=0x%02x, type=%d",
		evt->whoami, evt->status, evt->type);

	Aliro::Uwb::UltraWideBandImpl &impl = Aliro::Uwb::UltraWideBandImpl::Instance();

	switch (evt->whoami) {
	case UH_CORE_GET_DEV_INFO:

		if (evt->u.resp) {
			uci_dev_info_t const *info = &evt->u.resp->dev_info;
			snprintf(impl.mFwVersion, sizeof(impl.mFwVersion),
				 "MK8000-UCI:%u.%u-MAC:%u.%u-PHY:%u.%u",
				 info->uci_major_ver, info->uci_minor_ver,
				 info->mac_major_ver, info->mac_minor_ver,
				 info->phy_major_ver, info->phy_minor_ver);
			LOG_INF("Firmware version: %s", impl.mFwVersion);
		}
		break;
    case UH_CORE_GET_CAPS_INFO:
        if (evt->u.resp) {
            uci_dev_caps_t const *caps = &evt->u.resp->caps_info;
            uh_print_out_caps_info(caps);

            // Deep-copy the CCC/Aliro capabilities the protocol layer needs to
            // build M1/M3 and negotiate M2. The SDK's caps pointers are only
            // valid inside this callback, so snapshot everything now.
            Aliro::Uwb::AliroProtocol::DeviceCaps snapshot{};

            // Advertise only cfg_id 0x0000 in M1, matching OpenAliro reference.
            snapshot.configIds[0] = 0x0000;
            snapshot.configIdCount = 1;

            // Advertise only ps_combo 0x00 in M1, matching OpenAliro reference.
            snapshot.pulseShapeCombos[0] = 0x00;
            snapshot.pulseShapeComboCount = 1;

            snapshot.channelBitmask = caps->ccc_channel_bitmask;
            snapshot.slotBitmask = caps->ccc_slot_bitmask;
            // Advertise sync code indices 9-12 only (0x0F00), matching OpenAliro reference.
            // The module reports 0xFFFFFFFF but the phone intersects this with its own set;
            // restricting to the actually supported range avoids confusing the phone's selector.
            snapshot.syncCodeIndexBitmask = 0x00000F00;
            snapshot.hoppingConfigBitmask = caps->ccc_hop_cfg_bitmask;
            snapshot.minRanMultiplier = caps->ccc_min_ran_mult;
            snapshot.macModes = caps->aliro_supt_mac_modes;
            snapshot.valid = true;

            impl.mDeviceCaps = snapshot;
            impl.mSession.proto.SetCaps(snapshot);
            LOG_INF("Device caps captured: cfg_ids=%u, ps_combos=%u, ch=0x%02x, slots=0x%02x, sync=0x%08x, hop=0x%02x, min_ran=%u",
                snapshot.configIdCount, snapshot.pulseShapeComboCount,
                snapshot.channelBitmask, snapshot.slotBitmask,
                snapshot.syncCodeIndexBitmask,
                snapshot.hoppingConfigBitmask, snapshot.minRanMultiplier);
        }
        break;

	case UH_CORE_DEV_STATUS_NTF:
        LOG_INF("------UH_CORE_DEV_STATUS_NTF:");
		if (evt->u.ntf) {
			uci_dev_stat_ntf_t const *stat = &evt->u.ntf->dev_stat;
			LOG_INF("Device status: state=%d", stat->state);
		}
		break;
    case UH_CORE_GET_CFG:
        {
            uci_uwbs_resp_t const *resp = evt->u.resp;
            uci_get_params_t const *params = &resp->get_params;
            uci_parse_tlvs(params->num, params->tlvs, params->len, uh_print_out_tlv_info);
        }
        break;
	case UH_CORE_GENERIC_ERR_NTF:
        LOG_INF("------ UH_CORE_GENERIC_ERR_NTF:");
		break;

	default:
		LOG_INF("------ others event: whoami=%d", evt->whoami);
		break;
	}
}


static uint32_t sess_hdl;

void Aliro::Uwb::UltraWideBandImpl::HandleSessionCallback(uint32_t s_id, uint32_t handle, void *evt_ptr)
{
	uh_cb_evt_t const *evt = static_cast<uh_cb_evt_t const *>(evt_ptr);

	if (!evt) {
		LOG_ERR("Session callback: null event");
		return;
	}

	LOG_INF(" >> UWB Init >>> Session callback: s_id=%u, handle=%u, whoami=%d, status=0x%02x",
		s_id, handle, evt->whoami, evt->status);

	Aliro::Uwb::UltraWideBandImpl &impl = Aliro::Uwb::UltraWideBandImpl::Instance();
#if 0
    if (evt->type == UH_CB_EVT_IRET)
    {
        uci_uwbs_resp_t const *resp = evt->u.resp;
        if (evt->status == STATUS_OK)
        {
            // iret
            switch(evt->type){
                case UH_SESS_INIT:
                    LOG_INF("Session init response: id=%u, handle=%u, status=0x%02x",
                        s_id, handle, evt->status);
                break;
                case UH_SESS_GET_APP_CFG:
                    {
                        uci_get_params_t const *params = &resp->get_params;
                        uci_parse_tlvs(params->num, params->tlvs, params->len, uh_print_out_tlv_info);
                    }
                break;
                case UH_SESS_SET_APP_CFG:
                    {
                        uci_set_params_t const *set = &resp->set_params;
                        for (int32_t i = 0; i < set->num; i++)
                        {
                            uci_param_stat_t const *param = set->params + i;
                            LOG_INF("\ttag:[0x%02X] status:[0x%02X]\r", param->tag, param->status);
                        }
                    }
                break;
                default:
                    {
                        LOG_INF("\tapi async evt ignored!\r");
                    }
                break;           
            }
        }
    }
    else if (evt->type == UH_CB_EVT_NTF)
    {
        uci_uwbs_ntf_t const *ntf = evt->u.ntf;
        if (evt->status == STATUS_OK)
        {
            // ntf
            switch (evt->whoami)
            {
                case UH_SESS_STATUS_NTF:
                {
                    uci_sess_stat_ntf_t const *sess_stat = &ntf->sess_stat;
                    LOG_INF("\thandle:[0x%08X] state:[0x%02X] code:[0x%02X]\r", sess_stat->handle, sess_stat->state, sess_stat->code);

                    // NOTE:
                    // This demo starts a session whenever SESSION_STATE_IDLE is reported.
                    // However, SESSION_STATE_IDLE is also reported after uh_sess_stop().
                    // If the application intentionally stops a session, this branch will
                    // start it again, causing an unnecessary repeated start.
                    // Integrators should guard this with an explicit start condition/flag.
                    if (sess_stat->state == SESSION_STATE_IDLE)
                    {
                        uh_sess_start(mUwbs, sess_stat->handle);
                    }
                }
                break;

	                case UH_SESS_INFO_NTF:
	                {
	                    uci_sess_info_ntf_t const *sess_info = &ntf->sess_info;
	                    LOG_INF("\thandle:[0x%08X] block_idx:[%u]\r", sess_info->handle, sess_info->seq_num);

	                    if (sess_info->meas_type == UCI_MEAS_ALIRO_CNTRLR)
	                    {
	                        auto const *controller =
	                            reinterpret_cast<AliroControllerMeasurement const *>(sess_info->meas);

	                        for (int32_t i = 0; i < sess_info->meas_num; i++)
	                        {
	                            LOG_INF("\tstatus:[0x%02X] slot_index:[%u] rr_index:[%u] sts_index:[%u]\r",
	                                    controller->status, controller->slot_idx, controller->rr_idx, controller->sts_idx);

                            controller++;
                        }
	                    }
	                    else if (sess_info->meas_type == UCI_MEAS_ALIRO_CNTRLEE || sess_info->meas_type == UCI_MEAS_VEN_ALIRO_CNTRLEE)
	                    {
	                        auto const *controlee =
	                            reinterpret_cast<AliroControleeMeasurement const *>(sess_info->meas);

	                        LOG_INF("\tstatus:[0x%02X] slot_index:[%u] dist:[%u]cm anch_fom:[%u] init_fom:[%u]\r",
	                                controlee->status, controlee->slot_idx, controlee->dist, controlee->anch_fom, controlee->init_fom);

                        if(sess_info->meas_type == UCI_MEAS_VEN_ALIRO_CNTRLEE)
                        {
                        LOG_INF("\tazi:[%.1f]deg aoa_fom:[%u]\r", (double)controlee->azi , controlee->azi_fom);
                        }

                        #ifdef HAS_OLED
                            display_ranging_result(controlee->dist, 0);
                        #endif
                    }
                }
                break;

                case UH_VEND_DEBUG_CSI_INFO_NTF:
                {
                    uci_vend_debug_csi_ntf_t const *debug_csi = &ntf->debug_csi;
                    LOG_INF("\thandle:[0x%08X] block_idx:[%u] antenna:[0x%02X]\r", debug_csi->handle, debug_csi->block_idx, debug_csi->antenna);

                    if (debug_csi->status == 0)
                    {
                        LOG_INF("\tslot_idx:[UNKNOWN] dist:[%u]cm azi:[%.1f]deg aoa_fom:[%u]\r",
                                debug_csi->dist, (double)debug_csi->azi, debug_csi->azi_fom);

                        #ifdef HAS_OLED
                            display_ranging_result(debug_csi->dist, debug_csi->azi);
                        #endif
                    }
                    else
                    {
                        LOG_INF("\tranging failure status:[0x%04X]\r", debug_csi->status);
                    }
                }
                break;

                default:
                {
                    LOG_INF("\tntf evt ignored!\r");
                }
                break;
            }
        }
    }
    #else
    static uint32_t sess_hdl;

	switch (evt->whoami) {
    case UH_SESS_INIT:
    {
        LOG_INF("------ Session init response: id=%u, handle=%u, status=0x%02x",
            s_id, handle, evt->status);
        const uci_sess_init_t *sess_init = &evt->u.resp->sess_init;
        sess_hdl = sess_init->handle;
        // Capture the real session handle so start/stop/deinit can address it.
        impl.mSession.sessionHandle = sess_init->handle;
        break;
    }
	case UH_SESS_INFO_NTF:
		if (evt->u.ntf) {
			uci_sess_info_ntf_t const *info = &evt->u.ntf->sess_info;
			LOG_INF("------ Ranging notification: seq=%u, meas_num=%u",
				info->seq_num, info->meas_num);

			if (info->meas && info->meas_num > 0) {
				for (uint8_t i = 0; i < info->meas_num; i++) {
					uci_meas_t const *meas = &info->meas[i];

					if (info->meas_type == UCI_MEAS_ALIRO_CNTRLEE) {
						auto const *cntrlee = &meas->aliro_cntrlee;

						LOG_INF("Aliro ranging: dist=%u cm, status=%d",
							cntrlee->dist, cntrlee->status);

						uint8_t rangingBuffer[2];
						sys_put_be16(cntrlee->dist, rangingBuffer);

						Aliro::UwbRangingData rangingData{
							.mData = rangingBuffer,
							.mLength = sizeof(rangingBuffer)
						};

						if (impl.mCallbacks.mRangingData) {
							impl.mCallbacks.mRangingData(
								impl.mSession.sessionContext,
								rangingData);
						}
					}
				}
			}
		}
		break;

	case UH_SESS_STATUS_NTF:
		if (evt->u.ntf) {
			uci_sess_stat_ntf_t const *stat = &evt->u.ntf->sess_stat;
            LOG_INF(" ------ Session status: state=%d, code=%d",stat->state, stat->code);
            if (stat->state == SESSION_STATE_IDLE)
            {
                // Session reached IDLE. If we just programmed it after M4, start
                // ranging now. autoStart guards against restart after an
                // intentional uh_sess_stop() (which also reports IDLE).
                if (impl.mSession.autoStart)
                {
                    impl.mSession.autoStart = false;
                    int32_t sret = uh_sess_start(impl.mUwbs, stat->handle);
                    if (sret != UEC_SUCCESS) {
                        LOG_ERR("Auto-start failed: %d", sret);
                    } else {
                        LOG_INF("Ranging auto-started: handle=0x%08X", stat->handle);
                    }
                }
            }

			Aliro::RangingSessionState newState = impl.mSession.state;
			switch (stat->state) {
			case SESSION_STATE_INIT:
				newState = Aliro::RangingSessionState::Initialized;
				break;
			case SESSION_STATE_DEINIT:
				newState = Aliro::RangingSessionState::Uninitialized;
				impl.mSession.active = false;
				break;
			case SESSION_STATE_ACTIVE:
				newState = Aliro::RangingSessionState::Ranging;
				break;
			case SESSION_STATE_IDLE:
				newState = Aliro::RangingSessionState::Idle;
				break;
			}

			if (newState != impl.mSession.state) {
				impl.mSession.state = newState;
				if (impl.mCallbacks.mRangingSessionStateChanged) {
					impl.mCallbacks.mRangingSessionStateChanged(
						impl.mSession.sessionContext, newState);
				}
			}
		}
		break;

	case UH_SESS_SET_APP_CFG:
		LOG_INF("------ Session set-app-cfg response: status=0x%02x", evt->status);
		// This module firmware does not emit SESSION_STATUS_NTF(state=IDLE) after
		// the app config is applied, so the IDLE-triggered auto-start above never
		// fires. Once SET_APP_CONFIG succeeds the session is effectively IDLE, so
		// start ranging directly here. autoStart guards against a double start if
		// an IDLE notification ever does arrive.
		if (evt->status == STATUS_OK && impl.mSession.autoStart) {
			impl.mSession.autoStart = false;
			int32_t sret = uh_sess_start(impl.mUwbs, impl.mSession.sessionHandle);
			if (sret != UEC_SUCCESS) {
				LOG_ERR("Ranging start after SET_APP_CFG failed: %d", sret);
			} else {
				LOG_INF("Ranging started after SET_APP_CFG: handle=0x%08X",
					impl.mSession.sessionHandle);
			}
		}
		break;

	case UH_SESS_DEINIT:
		LOG_INF("------ Session deinit response: status=0x%02x", evt->status);
		impl.mSession.state = Aliro::RangingSessionState::Uninitialized;
		impl.mSession.active = false;
		break;

	case UH_SESS_START:
		LOG_INF("------ Session start response: status=0x%02x", evt->status);
		// DIAGNOSTIC: this firmware sends no SESSION_STATUS_NTF, so we have no
		// passive confirmation the module actually entered ACTIVE ranging. Query
		// the real session state to split "module is ranging, peer silent" (ACTIVE)
		// from "start returned OK but session fell back to IDLE" (config/retry).
		if (evt->status == STATUS_OK) {
			int32_t qret = uh_sess_get_state(impl.mUwbs, impl.mSession.sessionHandle);
			if (qret != UEC_SUCCESS) {
				LOG_ERR("GET_SESSION_STATE query failed: %d", qret);
			}
		}
		break;

	case UH_SESS_STOP:
		LOG_INF("------ Session stop response: status=0x%02x", evt->status);
		break;

	case UH_SESS_GET_STATE:
		if (evt->u.resp) {
			uint8_t state = evt->u.resp->sess_stat.state;
			const char *state_str =
				(state == 0) ? "DEINIT" :
				(state == 1) ? "INIT" :
				(state == 2) ? "ACTIVE" :
				(state == 3) ? "IDLE" :
				(state == 0xF0) ? "PEND" : "UNKNOWN";
			LOG_INF("------ GET_SESSION_STATE: state=%u (%s)", state, state_str);

			// ACTIVE  = module accepted the config, is ranging and permanently
			//           listening for the initiator's (phone's) Poll. Our side is
			//           correct per Aliro spec 12.1; the issue is on-air: the phone
			//           is not transmitting Polls, or STS/URSK/timing mismatch means
			//           the module can't decode them. NOTE: max_rr_retry=0 means
			//           "infinite retry / never stop" (UCI_APP_MAX_RR_RETRY, 0x2A),
			//           so a missed round does NOT drop us to IDLE.
			// IDLE    = session fell back after start. Since 41 03 reported 0 failed
			//           params and max_rr_retry=0 can't cause it, an IDLE here would
			//           point at URSK/session-key derivation or STS mismatch.
		}
		break;

	default:
		LOG_INF("------ Session event: whoami=%d", evt->whoami);
		break;
	}
#endif
}
