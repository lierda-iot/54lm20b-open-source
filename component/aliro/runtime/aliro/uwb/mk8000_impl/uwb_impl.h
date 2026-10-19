#pragma once

#include "aliro_proto.h"
#include "uwb.h"

#include <zephyr/kernel.h>
#include <cstddef>
#include <optional>

// Forward declarations for C types
struct _uwbs;
typedef struct _uwbs uwbs_t;

namespace Aliro::Uwb {

struct Mk8000SessionContext {
	uint32_t sessionId{0};
	uint32_t sessionHandle{0};  // MK8000 session handle from uh_sess_aliro_init
	UltraWideBand::SessionContextHandle sessionContext{UltraWideBand::SessionContextHandle::Nfc()};  // Aliro stack session context
	RangingSessionState state{RangingSessionState::Uninitialized};
	bool active{false};
	bool autoStart{false};  // Auto-start when entering IDLE state
	AliroProtocol proto{};  // Host-side Aliro M1..M4 protocol state machine
};

class UltraWideBandImpl final : public UltraWideBand {
public:
	static void HandleGeneralCallback(void *evt_ptr);
	static void HandleSessionCallback(uint32_t s_id, uint32_t handle, void *evt_ptr);

private:
	friend class UltraWideBand;
	friend UltraWideBand &UltraWideBandInstance();
	friend UltraWideBandImpl &UltraWideBandInstanceImpl();

	static UltraWideBandImpl &Instance()
	{
		static UltraWideBandImpl sInstance;
		return sInstance;
	}

	int _Init(const Callbacks &callbacks);
	int _Deinit();
	void _BleTimeSync();
	int _HandleBleMessage(const uint8_t *data, size_t length, SessionContextHandle sessionContextData);
	int _ConfigureRangingSession(SessionIdentifier sessionId, const CryptoTypes::Ursk &ursk,
				     ProtocolVersion protocolVersion,
				     SessionContextHandle sessionContextHandle);
	int _InitiateRangingSession(SessionContextHandle sessionContextData);
	int _TerminateRangingSession(SessionContextHandle sessionContextData);
	int _SuspendRangingSession(SessionContextHandle sessionContextData);
	int _ResumeRangingSession(SessionContextHandle sessionContextData);
	// Fill uh_aliro_params_t from the completed M1..M4 negotiation and issue
	// uh_sess_aliro_init (radio auto-starts on IDLE). Called after M4.
	int ProgramRadioFromNegotiation();
	const char *_GetFirmwareVersion();
	bool _IsInitialized();
	int _StartRadarSession() { return -ENOSYS; }
	void _StopRadarSession() {}

	UltraWideBandImpl() = default;
	~UltraWideBandImpl() = default;

	UltraWideBandImpl(const UltraWideBandImpl &) = delete;
	UltraWideBandImpl &operator=(const UltraWideBandImpl &) = delete;
	UltraWideBandImpl(UltraWideBandImpl &&) = delete;
	UltraWideBandImpl &operator=(UltraWideBandImpl &&) = delete;

	Callbacks mCallbacks{};
	bool mInitialized{false};
	uwbs_t *mUwbs{nullptr};
	char mFwVersion[32]{"MK8000-Unknown"};
	Mk8000SessionContext mSession{};
	// Device capabilities snapshot (from UH_CORE_GET_CAPS_INFO); survives session
	// resets so it can be re-applied to each new session's protocol instance.
	AliroProtocol::DeviceCaps mDeviceCaps{};
};

inline UltraWideBand &UltraWideBandInstance()
{
	return UltraWideBandImpl::Instance();
}

inline UltraWideBandImpl &UltraWideBandInstanceImpl()
{
	return UltraWideBandImpl::Instance();
}

} // namespace Aliro::Uwb
