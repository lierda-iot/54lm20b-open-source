/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <vector>

extern "C" {
// Included to be able to access the aliro_uwb_session members directly in tests.
#include "../src/aliro_uwb_adapter_private.h"
#include "../src/aliro_uwb_msg_spec.h"

#include <aliro_uwb_adapter/aliro_uwb_adapter.h>
#include <aliro_uwb_adapter/aliro_uwb_session.h>
#include <cherry/cherry.h>
#include <cherry/cherry_ccc.h>
#include <qmalloc.h>
}

#include "mock_cherry.hh"
#include "mock_cherry_ccc.hh"
#include "mock_qmalloc.hh"
#include "stub_aliro_messages.hh"

#define ALIRO_UWB_URSK_SIZE 32
#define ALIRO_HEADER_LENGTH 4

using testing::Return;
using testing::StrictMock;
using testing::MockFunction;
using testing::_;

void cherry_core_cb(struct cherry_core_event *, void *);
void aliro_uwb_session_cb(struct aliro_uwb_session_event *, void *);
void aliro_uwb_adapter_transmit_message_cb(struct aliro_uwb_message *, struct aliro_uwb_session *,
					   void *, bool);

/**
 * Helper struct to associate a user-friendly name to a aliro_uwb_message
 */
struct NamedMessage {
	const std::string name;
	const std::function<aliro_uwb_message *()> message_builder;
};

class AliroUwbSession : public ::testing::Test {
    public:
	static constexpr uint32_t default_session_id = 12;

	void SetUp() override
	{
		Qmalloc.implicit_call();

		cherry_ctx = (struct cherry *)qmalloc(10);

		adapter_ctx = aliro_uwb_adapter_create_reader(cherry_ctx, &caps, &config);
		EXPECT_NE(adapter_ctx, nullptr);
	}

	void TearDown() override
	{
		aliro_uwb_adapter_destroy(adapter_ctx);
		qfree(cherry_ctx);
	}

	struct aliro_uwb_session *createSession(uint32_t session_id = default_session_id)
	{
		session_ctx =
			aliro_uwb_session_create(adapter_ctx, session_id, &aliro_uwb_session_cb,
						 &aliro_uwb_adapter_transmit_message_cb, this);

		EXPECT_NE(session_ctx, nullptr);

		EXPECT_EQ(session_ctx->aliro_ctx, adapter_ctx);
		EXPECT_EQ(session_ctx->session_id, session_id);
		EXPECT_EQ(session_ctx->callback, &aliro_uwb_session_cb);
		EXPECT_EQ(session_ctx->transmit, &aliro_uwb_adapter_transmit_message_cb);
		EXPECT_EQ(session_ctx->user_data, this);
		EXPECT_EQ(session_ctx->ccc_session, nullptr);
		EXPECT_EQ(session_ctx->ursk, nullptr);
		EXPECT_EQ(session_ctx->time_offset, 0);

		return session_ctx;
	}

	void ReceiveInitMessage()
	{
		auto msg = build_ranging_init_message();
		// Expect the transmit callback to be called once with the M1 message.
		ExpectTransmitMessage(true);
		EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
		qfree(msg);
	}

	void ReceiveM2()
	{
		ReceiveInitMessage();
		// Expect the transmit callback to be called once with the M3 message.
		ExpectTransmitMessage(true);
		auto msg = build_m2_message();
		EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
		qfree(msg);
	}

	void ExpectCccSessionToBase()
	{
		EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_to_base)
			.WillRepeatedly([](struct cherry_ccc_session *session) {
				/* cherry_ccc_session_to_base is used to access
				cherry_ccc_session->session_base through an opaque cherry_session
				pointer. Pointer value is irrelevant as all calls will be mocked, we
				just need the mock to return a valid pointer. */
				return (struct cherry_session *)session;
			});
	}

	void ExpectAliroResponderCreation()
	{
		ExpectCccSessionToBase();
		EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_create_aliro_responder)
			.WillOnce([&](struct cherry *, cherry_ccc_cb_t callback, void *,
				      struct cherry_ccc_aliro_session_config *) {
				/* CCC session must be created with a callback. */
				EXPECT_NE(callback, nullptr);
				/* Save the callback at fixture level to be able to call it
				from the tests. */
				ccc_cb = callback;
				/* cherry_ccc_session content is irrelevant as it will only be
				used in mocked calls, just allocate it to its not null. */
				return (struct cherry_ccc_session *)qmalloc(10);
			});
	}

	void InitializeSession()
	{
		ExpectAliroResponderCreation();

		EXPECT_CALL(mock_cherry, cherry_session_set_antennas)
			.WillOnce([&](struct cherry_session *session, uint8_t tx_antenna_set,
				      uint8_t rx_antenna_set) {
				EXPECT_EQ(session, (cherry_session *)session_ctx->ccc_session);
				EXPECT_EQ(tx_antenna_set, config.r1_antennas[0]);
				EXPECT_EQ(rx_antenna_set, config.r1_antennas[1]);
				return CHERRY_ERR_NONE;
			});

		EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_round2_antennas)
			.WillOnce([&](struct cherry_ccc_session *session, uint8_t tx_antenna_set,
				      uint8_t rx_antenna_set) {
				EXPECT_EQ(session, session_ctx->ccc_session);
				EXPECT_EQ(tx_antenna_set, config.r2_antennas[0]);
				EXPECT_EQ(rx_antenna_set, config.r2_antennas[1]);
				return CHERRY_ERR_NONE;
			});

		EXPECT_CALL(mock_cherry, cherry_session_start).WillOnce(Return(CHERRY_ERR_NONE));

		ReceiveM2();

		auto m4_msg = build_m4_message();
		EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, m4_msg),
			  ALIRO_UWB_ERR_NONE);
		qfree(m4_msg);
	}

	void SuspendSession()
	{
		EXPECT_CALL(mock_cherry, cherry_session_stop).WillOnce(Return(CHERRY_ERR_NONE));
		EXPECT_EQ(aliro_uwb_session_forced_suspend(session_ctx), ALIRO_UWB_ERR_NONE);
	}

	void SendSessionDeinitEvent()
	{
		EXPECT_NE(ccc_cb, nullptr) << "Session not initialized";

		struct cherry_ccc_event *event =
			(struct cherry_ccc_event *)qmalloc(sizeof(struct cherry_ccc_event));
		event->type = CHERRY_CCC_EVENT_TYPE_SESSION_STATUS;
		event->data.status = (struct cherry_ccc_session_event_session_status *)qmalloc(
			sizeof(struct cherry_ccc_session_event_session_status));
		event->data.status->session_state = CHERRY_CCC_SESSION_STATE_DEINIT;

		SendCccEvent(event);
	}

	void SendCccEvent(struct cherry_ccc_event *event, bool expect_cb = true)
	{
		EXPECT_NE(ccc_cb, nullptr) << "Session not initialized";
		EXPECT_NE(event, nullptr);

		if (expect_cb)
			EXPECT_CALL(mock_aliro_uwb_session_event_cb, Call(_, _))
				.WillOnce([&](struct aliro_uwb_session_event *e, void *) {
					EXPECT_NE(e, nullptr);
					EXPECT_EQ(e->type, event->type);
				});

		ccc_cb(event, session_ctx);
	}

	void ExpectTransmitMessage(bool timeout)
	{
		EXPECT_CALL(mock_aliro_uwb_adapter_transmit_cb, Call(_, session_ctx, this, timeout))
			.Times(1);
	}

	/**
	 * Checks that the given message is rejected from the given state. This takes in Named
	 * Message and a state to provide an explicit error if expectation is not met, for example:
	 *
	 * Expected equality of these values:
	 *  ALIRO_UWB_ERR_INVALID_STATE
	 * 		Which is: 9
	 *  aliro_uwb_session_message_handle(session_ctx, msg)
	 * 		Which is: 0
	 *
	 * Message 'Initiate Ranging' must be rejected from state 'CREATED'
	 */
	void TestMessageRejected(const std::string &state, const NamedMessage &message)
	{
		const auto &msg = message.message_builder();
		EXPECT_EQ(ALIRO_UWB_ERR_INVALID_STATE,
			  aliro_uwb_session_message_handle(session_ctx, msg))
			<< "Message '" << message.name << "' must be rejected from state '" << state
			<< "'" << std::endl;
		qfree(msg);
	}

	/**
	 * Checks that a set of messages are rejected from the given state.
	 * for example, from CREATED state, only Ranging Init message is accepted, so
	 * - M2
	 * - M4
	 * - Suspend Request
	 * - Suspend Response
	 * - Resume Request
	 * - Resume Response
	 * - Setup Later
	 * - Resume Later
	 * must all be rejected.
	 *
	 * Instead of writing one test for all possible message / state combinations,
	 * this allows to define a set of messages that are invalid, submit them all
	 * to aliro_uwb_session_message_handle() and check that it return
	 * ALIRO_UWB_ERR_INVALID_STATE.
	 */
	void TestMessagesRejected(const std::string &state,
				  const std::vector<NamedMessage> &messages)
	{
		for (const auto &message : messages) {
			// Check that it is rejected from the session state
			// defined in the current fixture.
			TestMessageRejected(state, message);
		}
	}

	void DestroySession()
	{
		if (session_ctx->ccc_session) {
			EXPECT_CALL(mock_cherry, cherry_session_destroy)
				.WillOnce([&](struct cherry_session *session) { qfree(session); });

			SendSessionDeinitEvent();
		}
		aliro_uwb_session_destroy(session_ctx);
	}

	struct cherry *cherry_ctx;
	struct aliro_uwb_adapter *adapter_ctx;
	struct aliro_uwb_session *session_ctx;

	const uint8_t ursk[ALIRO_UWB_URSK_SIZE] = {
		0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B,
		0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16,
		0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20
	};

	StrictMock<MockQmalloc> Qmalloc;

	StrictMock<MockCherry> mock_cherry;
	StrictMock<MockCherryCcc> mock_cherry_ccc;

	StrictMock<MockFunction<void(struct cherry_core_event *, void *)> > mock_cherry_core_cb;
	StrictMock<MockFunction<void(struct aliro_uwb_session_event *, void *)> >
		mock_aliro_uwb_session_event_cb;
	StrictMock<MockFunction<void(struct aliro_uwb_message *, struct aliro_uwb_session *, void *,
				     bool)> >
		mock_aliro_uwb_adapter_transmit_cb;

	cherry_ccc_cb_t ccc_cb = nullptr;

	const NamedMessage InitiateRanging{ "Initiate Ranging",
					    []() { return build_ranging_init_message(); } };

	const NamedMessage M2{ "M2", []() { return build_m2_message(); } };

	const NamedMessage M4{ "M4", []() { return build_m4_message(); } };

	const NamedMessage SuspendRequest{ "Suspend Request", [this]() {
						  return build_suspend_request_message(
							  session_ctx->session_id);
					  } };

	const NamedMessage SuspendResponse{ "Suspend Response", []() {
						   return build_suspend_response_message(
							   ALIRO_UWB_RANGING_SERVICE_STATUS_ACCEPT);
					   } };

	const NamedMessage ResumeResponse{ "Resume Response", []() {
						  return build_resume_response_message(
							  ALIRO_UWB_RANGING_SERVICE_STATUS_ACCEPT);
					  } };

	const NamedMessage SetupLater{ "Setup Later",
				       []() { return build_setup_later_message(); } };

	const NamedMessage ResumeLater{ "Resume Later",
					[]() { return build_resume_later_message(); } };

	const NamedMessage RangingSuspended{
		"Ranging Suspended", []() { return build_ranging_session_suspended_message(); }
	};

	const NamedMessage ResumeNotification{ "Ranging Resume notification",
					       []() { return build_ranging_resume_message(); } };

    private:
	uint16_t protocol_versions = 0xDEAD;
	uint16_t uwb_configs = 0xBEEF;
	uint8_t pulse_shape_combos = 0xFF;

	struct cherry_ccc_capabilities ccc_caps = {
		.hopping_config_bitmask = 0x12,
		.protocol_versions = { .len = 1, .items = &protocol_versions },
		.uwb_configs = { .len = 1, .items = &uwb_configs },
		.pulse_shape_combos = { .len = 1, .items = &pulse_shape_combos },
	};

	struct cherry_core_event_device_capabilities caps = { .ccc_capabilities = &ccc_caps };

	struct aliro_uwb_adapter_reader_config config = {
		.min_ran_multiplier = 0x01,
		.preferred_hopping_configs = {
			.configs = {
				ALIRO_HOPPING_CONFIG_DISABLED,
				ALIRO_HOPPING_CONFIG_CONTINUOUS_DEFAULT,
				ALIRO_HOPPING_CONFIG_ADAPTIVE_DEFAULT
			},
			.count = 3,
		},
		.mac_mode = 0x00,
		.r1_antennas = { 0x00, 0x01 },
		.r2_antennas = { 0x02, 0x03 },
	};
};

class AliroUwbSessionCreated : public AliroUwbSession {
    public:
	void SetUp() override
	{
		AliroUwbSession::SetUp();
		session_ctx = createSession();
	}

	void TearDown() override
	{
		DestroySession();
		AliroUwbSession::TearDown();
	}
};

class AliroUwbSessionM1Sent : public AliroUwbSessionCreated {
    public:
	void SetUp() override
	{
		AliroUwbSessionCreated::SetUp();
		// Receive the M1 message to move session to M1_SENT state.
		ReceiveInitMessage();
	}
};

class AliroUwbSessionM3Sent : public AliroUwbSessionCreated {
    public:
	void SetUp() override
	{
		AliroUwbSessionCreated::SetUp();
		/* Receive M2 message to move session to M3_SENT */
		ReceiveM2();
	}
};

class AliroUwbSessionRanging : public AliroUwbSessionCreated {
    public:
	void SetUp() override
	{
		AliroUwbSessionCreated::SetUp();
		InitializeSession();
	}
};

class AliroUwbSessionSuspendRequested : public AliroUwbSessionRanging {
    public:
	void SetUp() override
	{
		AliroUwbSessionRanging::SetUp();
		// aliro_uwb_session_suspend() will send Suspend Request message
		ExpectTransmitMessage(true);
		EXPECT_EQ(aliro_uwb_session_suspend(session_ctx), ALIRO_UWB_ERR_NONE);
	}
};

class AliroUwbSessionSuspended : public AliroUwbSessionRanging {
    public:
	void SetUp() override
	{
		AliroUwbSessionRanging::SetUp();
		SuspendSession();
	}
};

class AliroUwbSessionResumeRequested : public AliroUwbSessionSuspended {
    public:
	void SetUp() override
	{
		AliroUwbSessionSuspended::SetUp();
		// aliro_uwb_session_resume() will send Resume Request message
		ExpectTransmitMessage(true);
		EXPECT_EQ(aliro_uwb_session_resume(session_ctx), ALIRO_UWB_ERR_NONE);
	}
};

inline void cherry_core_cb(struct cherry_core_event *event, void *user_data)
{
	AliroUwbSession *s = static_cast<AliroUwbSession *>(user_data);
	s->mock_cherry_core_cb.Call(event, user_data);

	cherry_core_event_free(event);
}

inline void aliro_uwb_session_cb(struct aliro_uwb_session_event *event, void *user_data)
{
	AliroUwbSession *s = static_cast<AliroUwbSession *>(user_data);
	s->mock_aliro_uwb_session_event_cb.Call(event, user_data);

	EXPECT_CALL(s->mock_cherry_ccc, cherry_ccc_event_free)
		.WillOnce([](struct cherry_ccc_event *event) {
			qfree(event->data.status);
			qfree(event);
		});

	aliro_uwb_session_event_free(event);
}

inline void aliro_uwb_adapter_transmit_message_cb(struct aliro_uwb_message *message,
						  struct aliro_uwb_session *session,
						  void *user_data, bool timeout)
{
	AliroUwbSession *s = static_cast<AliroUwbSession *>(user_data);
	s->mock_aliro_uwb_adapter_transmit_cb.Call(message, session, user_data, timeout);

	aliro_uwb_session_message_free(message);
}
