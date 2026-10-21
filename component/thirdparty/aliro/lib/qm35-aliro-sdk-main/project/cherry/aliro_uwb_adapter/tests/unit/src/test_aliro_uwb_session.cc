/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "aliro_uwb_session_fixture.hh"
#include "utils.hh"

TEST_F(AliroUwbSession, session_create_no_adapter)
{
	EXPECT_EQ(aliro_uwb_session_create(nullptr, 0, nullptr, nullptr, this), nullptr);
}

TEST_F(AliroUwbSession, session_create_no_callback)
{
	EXPECT_EQ(aliro_uwb_session_create(adapter_ctx, 0, nullptr, nullptr, this), nullptr);
}

TEST_F(AliroUwbSession, session_create_no_transmit_callback)
{
	EXPECT_EQ(aliro_uwb_session_create(adapter_ctx, 0, &aliro_uwb_session_cb, nullptr, this),
		  nullptr);
}

TEST_F(AliroUwbSessionCreated, session_init_with_no_diags_conf_set_does_not_set_diags)
{
	/* No diags were configured on the adapter, set_diagnostics shall never
	be called.*/
	EXPECT_CALL(mock_cherry, cherry_session_set_diagnostics).Times(0);
	InitializeSession();
}

TEST_F(AliroUwbSession, failing_to_set_diags_on_init_destroys_session)
{
	const struct cherry_common_diag_cfg diag_config {
	};
	aliro_uwb_adapter_set_diagnostics(adapter_ctx, diag_config);

	session_ctx = createSession();

	ExpectAliroResponderCreation();

	EXPECT_CALL(mock_cherry, cherry_session_set_antennas).WillOnce(Return(CHERRY_ERR_NONE));
	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_round2_antennas)
		.WillOnce(Return(CHERRY_ERR_NONE));

	EXPECT_CALL(mock_cherry, cherry_session_set_diagnostics)
		.WillOnce(Return(CHERRY_ERR_INTERNAL));

	EXPECT_CALL(mock_cherry, cherry_session_destroy).Times(1);

	ReceiveM2();
	auto msg = build_m4_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_INTERNAL);
	qfree(msg);
	DestroySession();
}

TEST_F(AliroUwbSession, session_init_with_diags_config_calls_cherry_set_diagnostics)
{
	const struct cherry_common_diag_cfg diag_config = {
		.extra_status = true,
		.aoa = true,
	};

	aliro_uwb_adapter_set_diagnostics(adapter_ctx, diag_config);

	session_ctx = createSession();

	EXPECT_CALL(mock_cherry, cherry_session_set_diagnostics)
		.WillOnce([&](struct cherry_session *session, struct cherry_common_diag_cfg config,
			      bool use_fallback) {
			EXPECT_EQ(session, (struct cherry_session *)session_ctx->ccc_session);
			EXPECT_THAT(config, DIAG_CONFIG_EQ(diag_config));
			EXPECT_FALSE(use_fallback);
			return CHERRY_ERR_NONE;
		});

	InitializeSession();
	DestroySession();
}

TEST_F(AliroUwbSessionCreated, set_ursk_no_session)
{
	EXPECT_EQ(aliro_uwb_session_set_ursk(nullptr, nullptr), ALIRO_UWB_ERR_INVALID_PARAMETER);
}

TEST_F(AliroUwbSessionCreated, set_ursk_no_ursk)
{
	EXPECT_EQ(aliro_uwb_session_set_ursk(session_ctx, nullptr),
		  ALIRO_UWB_ERR_INVALID_PARAMETER);
}

TEST_F(AliroUwbSessionCreated, set_ursk_success)
{
	EXPECT_EQ(aliro_uwb_session_set_ursk(session_ctx, ursk), ALIRO_UWB_ERR_NONE);
	EXPECT_EQ(memcmp(session_ctx->ursk, ursk, ALIRO_UWB_URSK_SIZE), 0);
}

TEST_F(AliroUwbSessionCreated, set_time_offset_no_session)
{
	EXPECT_EQ(aliro_uwb_session_set_time_offset(nullptr, 0), ALIRO_UWB_ERR_INVALID_PARAMETER);
}

TEST_F(AliroUwbSessionCreated, set_time_offset_success)
{
	int64_t time_offset = 123456789;

	EXPECT_EQ(aliro_uwb_session_set_time_offset(session_ctx, time_offset), ALIRO_UWB_ERR_NONE);
	EXPECT_EQ(session_ctx->time_offset, time_offset);
}

TEST_F(AliroUwbSessionCreated, session_init_setup_no_session)
{
	EXPECT_EQ(aliro_uwb_session_init_setup(nullptr), ALIRO_UWB_ERR_INVALID_PARAMETER);
}

TEST_F(AliroUwbSessionCreated, session_init_setup_success)
{
	ExpectTransmitMessage(true);

	EXPECT_EQ(aliro_uwb_session_init_setup(session_ctx), ALIRO_UWB_ERR_NONE);
	// The M1 message should be created and transmitted.
	// The message is not checked here, but the test ensures that the
	// transmit callback is called once.

	EXPECT_EQ(session_ctx->ccc_aliro_config.session_id, session_ctx->session_id);
}

TEST_F(AliroUwbSessionCreated, session_init_with_ursk)
{
	EXPECT_EQ(aliro_uwb_session_set_ursk(session_ctx, ursk), ALIRO_UWB_ERR_NONE);

	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_ursk)
		.WillOnce([&](struct cherry_ccc_session *session, const uint8_t *ursk) {
			EXPECT_EQ(session, (struct cherry_ccc_session *)session_ctx->ccc_session);
			EXPECT_EQ(memcmp(ursk, this->ursk, ALIRO_UWB_URSK_SIZE), 0);
			return CHERRY_ERR_NONE;
		});

	InitializeSession();
}

TEST_F(AliroUwbSessionCreated, set_ursk_failed)
{
	EXPECT_EQ(aliro_uwb_session_set_ursk(session_ctx, ursk), ALIRO_UWB_ERR_NONE);

	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_ursk)
		.WillOnce([&](struct cherry_ccc_session *session, const uint8_t *ursk) {
			EXPECT_EQ(session, (struct cherry_ccc_session *)session_ctx->ccc_session);
			EXPECT_EQ(memcmp(ursk, this->ursk, ALIRO_UWB_URSK_SIZE), 0);
			return CHERRY_ERR_INTERNAL;
		});

	ExpectAliroResponderCreation();

	EXPECT_CALL(mock_cherry, cherry_session_destroy).WillOnce(Return());

	ReceiveM2();
	auto msg = build_m4_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_INTERNAL);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, session_init_with_selected_protocol_version)
{
	EXPECT_EQ(cherry_ccc_session_set_protocol_version(session_ctx, selected_protocol_version),
		  ALIRO_UWB_ERR_NONE);

	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_protocol_version)
		.WillOnce([&](struct cherry_ccc_session *session,
			      uint16_t selected_protocol_version) {
			EXPECT_EQ(session, (struct cherry_ccc_session *)session_ctx->ccc_session);
			EXPECT_EQ(memcmp(selected_protocol_version, this->selected_protocol_version,
					 sizeof(selected_protocol_version)),
				  0);
			return CHERRY_ERR_NONE;
		});

	InitializeSession();
}

TEST_F(AliroUwbSession, message_handle_no_session)
{
	EXPECT_EQ(aliro_uwb_session_message_handle(nullptr, nullptr),
		  ALIRO_UWB_ERR_INVALID_PARAMETER);
}

TEST_F(AliroUwbSessionCreated, message_handle_no_message)
{
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, nullptr),
		  ALIRO_UWB_ERR_INVALID_PARAMETER);
}

TEST_F(AliroUwbSessionCreated, message_handle_empty_message)
{
	auto msg = build_m2_message();
	// Set the length to 0 to simulate an empty message.
	msg->len = 0;

	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_MSG_MALFORMED);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, message_handle_invalid_message_length)
{
	uint16_t payload_length = 5;

	auto msg = build_m2_message();
	// Alter the length to be different from the real payload length.
	msg->len = ALIRO_HEADER_LENGTH + 1;

	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_MSG_MALFORMED);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, message_handle_protocol_not_supported)
{
	auto msg = build_m2_message();
	// Override the protocol to an unsupported value.
	msg->data[0] = 0xFF;

	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg),
		  ALIRO_UWB_ERR_MESSAGE_UNSUPPORTED);
	qfree(msg);
}

TEST_F(AliroUwbSessionM1Sent, message_handle_invalid_messages_are_rejected)
{
	TestMessagesRejected("M1_SENT",
			     { InitiateRanging, M4, SuspendRequest, SuspendResponse, ResumeResponse,
			       ResumeLater, RangingSuspended, ResumeNotification });
}

TEST_F(AliroUwbSessionM1Sent, message_handle_m2_is_accepted_and_sends_m3)
{
	// Handling M2 will send M3
	ExpectTransmitMessage(true);
	const auto &msg = build_m2_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionM1Sent, message_handle_setup_later_is_accepted)
{
	const auto &msg = build_setup_later_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionM1Sent, setup_can_be_done_again_after_setup_later_received)
{
	const auto &msg = build_setup_later_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
	ExpectTransmitMessage(true);
	EXPECT_EQ(aliro_uwb_session_init_setup(session_ctx), ALIRO_UWB_ERR_NONE);
}

TEST_F(AliroUwbSessionM3Sent, message_handle_invalid_messages_are_rejected)
{
	TestMessagesRejected("M3_SENT",
			     { InitiateRanging, M2, SuspendRequest, SuspendResponse, ResumeResponse,
			       SetupLater, ResumeLater, RangingSuspended, ResumeNotification });
}

TEST_F(AliroUwbSessionCreated, message_handle_m4_is_accepted_and_starts_ranging)
{
	InitializeSession();
}

TEST_F(AliroUwbSessionM3Sent, session_init_create_aliro_responder_failed)
{
	ExpectCccSessionToBase();

	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_create_aliro_responder)
		.WillOnce([&](struct cherry *, cherry_ccc_cb_t, void *,
			      struct cherry_ccc_aliro_session_config *) {
			return nullptr; // Simulate failure
		});

	auto msg = build_m4_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_INTERNAL);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, session_init_set_antennas_failed)
{
	ExpectAliroResponderCreation();

	EXPECT_CALL(mock_cherry, cherry_session_set_antennas)
		.WillOnce([&](struct cherry_session *session, uint8_t tx_antenna_set,
			      uint8_t rx_antenna_set) { return CHERRY_ERR_INTERNAL; });

	EXPECT_CALL(mock_cherry, cherry_session_destroy).WillOnce(Return());

	ReceiveM2();
	auto msg = build_m4_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_INTERNAL);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, session_init_set_round2_antennas_failed)
{
	ExpectAliroResponderCreation();

	EXPECT_CALL(mock_cherry, cherry_session_set_antennas)
		.WillOnce([&](struct cherry_session *session, uint8_t tx_antenna_set,
			      uint8_t rx_antenna_set) { return CHERRY_ERR_NONE; });

	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_round2_antennas)
		.WillOnce([&](struct cherry_ccc_session *session, uint8_t tx_antenna_set,
			      uint8_t rx_antenna_set) { return CHERRY_ERR_INTERNAL; });

	EXPECT_CALL(mock_cherry, cherry_session_destroy).WillOnce(Return());

	ReceiveM2();
	auto msg = build_m4_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_INTERNAL);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, session_init_start_failed)
{
	ExpectAliroResponderCreation();

	EXPECT_CALL(mock_cherry, cherry_session_set_antennas)
		.WillOnce([&](struct cherry_session *session, uint8_t tx_antenna_set,
			      uint8_t rx_antenna_set) { return CHERRY_ERR_NONE; });

	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_round2_antennas)
		.WillOnce([&](struct cherry_ccc_session *session, uint8_t tx_antenna_set,
			      uint8_t rx_antenna_set) { return CHERRY_ERR_NONE; });

	EXPECT_CALL(mock_cherry, cherry_session_start).WillOnce(Return(CHERRY_ERR_INTERNAL));

	EXPECT_CALL(mock_cherry, cherry_session_destroy).WillOnce(Return());

	ReceiveM2();
	auto msg = build_m4_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_INTERNAL);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, aliro_message_config)
{
	uint16_t expected_uwb_config_id = 0xBEEF;
	uint8_t expected_pulse_shape_combo = 0x02;
	uint8_t expected_channel_bitmask = 0x01; // Channel 5
	uint32_t expected_sync_code_index_bitmask = 0x00000F00;
	uint8_t expected_ran_multiplier = 0x01;
	uint8_t expected_slot_bitmask = 0x7C;
	uint8_t expected_hopping_configuration_bitmask = 0x90;
	uint8_t expected_vendor = 0x01;

	uint32_t expected_sts_index = 0x12345678;
	uint64_t expected_uwb_time = 0x0000000000000000;
	uint32_t expected_hop_mode_key = 0x12345678;
	uint8_t expected_sync_code_index = 0;

	// Expect the transmit callback to be called once with the M1 message.
	ExpectTransmitMessage(true);

	EXPECT_EQ(aliro_uwb_session_init_setup(session_ctx), ALIRO_UWB_ERR_NONE);

	// Expect the transmit callback to be called once with the M3 message.
	ExpectTransmitMessage(true);

	{
		auto msg =
			build_m2_message(expected_uwb_config_id, expected_pulse_shape_combo,
					 expected_channel_bitmask, expected_sync_code_index_bitmask,
					 expected_ran_multiplier, expected_slot_bitmask,
					 expected_hopping_configuration_bitmask, expected_vendor);
		EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
		qfree(msg);
	}

	ExpectCccSessionToBase();
	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_create_aliro_responder)
		.WillOnce([&](struct cherry *, cherry_ccc_cb_t cb, void *,
			      struct cherry_ccc_aliro_session_config *ccc_aliro_config) {
			ccc_cb = cb;

			EXPECT_EQ(ccc_aliro_config->session_id, session_ctx->session_id);
			EXPECT_EQ(ccc_aliro_config->uwb_config_id, expected_uwb_config_id);
			EXPECT_EQ(ccc_aliro_config->channel,
				  expected_channel_bitmask == 0x01 ? 5 : 9);
			EXPECT_EQ(ccc_aliro_config->mac_mode, 0);
			EXPECT_EQ(memcmp(ccc_aliro_config->hop_mode_key, &expected_hop_mode_key,
					 sizeof(expected_hop_mode_key)),
				  0);
			EXPECT_EQ(ccc_aliro_config->hopping_config_bitmask, 0x80);
			EXPECT_EQ(ccc_aliro_config->hopping_mode, 0x00); /* Disabled. */
			EXPECT_EQ(ccc_aliro_config->pulse_shape_combo, expected_pulse_shape_combo);
			EXPECT_EQ(ccc_aliro_config->ranging_duration_ms,
				  expected_ran_multiplier * 96);
			EXPECT_EQ(ccc_aliro_config->slot_per_rr, 12);
			EXPECT_EQ(ccc_aliro_config->sts_index, expected_sts_index);
			EXPECT_EQ(ccc_aliro_config->uwb_time_us, expected_uwb_time);

			return (struct cherry_ccc_session *)qmalloc(10);
		});

	EXPECT_CALL(mock_cherry, cherry_session_set_antennas).WillOnce(Return(CHERRY_ERR_NONE));

	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_round2_antennas)
		.WillOnce(Return(CHERRY_ERR_NONE));

	EXPECT_CALL(mock_cherry, cherry_session_start).WillOnce(Return(CHERRY_ERR_NONE));

	{
		auto msg = build_m4_message(expected_sts_index, expected_uwb_time,
					    expected_hop_mode_key, expected_sync_code_index);
		EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
		qfree(msg);
	}
}

TEST_F(AliroUwbSessionRanging, message_handle_invalid_messages_are_rejected)
{
	TestMessagesRejected("RANGING", { InitiateRanging, M2, M4, SuspendResponse, ResumeResponse,
					  SetupLater, ResumeLater, ResumeNotification });
}

/* Suspend tests */
TEST_F(AliroUwbSessionRanging, message_handle_ranging_service_suspend_request_success)
{
	EXPECT_CALL(mock_cherry, cherry_session_stop(_))
		.WillOnce([&](struct cherry_session *session) {
			EXPECT_EQ(session, (struct cherry_session *)session_ctx->ccc_session);
			return CHERRY_ERR_NONE;
		});

	// Expect the transmit callback to be called once with the suspend response message.
	ExpectTransmitMessage(false);

	auto msg = build_suspend_request_message(session_ctx->session_id);
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionRanging,
       message_handle_ranging_service_suspend_request_failed_sends_reject_status)
{
	EXPECT_CALL(mock_cherry, cherry_session_stop(_)).WillOnce(Return(CHERRY_ERR_INTERNAL));

	// Expect the transmit callback to be called once with the suspend response message.
	// and status reject
	ExpectTransmitMessage(false);

	EXPECT_CALL(mock_cherry, cherry_session_destroy).WillOnce(Return());

	auto msg = build_suspend_request_message(session_ctx->session_id);
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionRanging,
       message_handle_ranging_service_suspend_response_rejected_does_not_stop_session)
{
	// Reader requests suspension
	ExpectTransmitMessage(true);
	EXPECT_EQ(aliro_uwb_session_suspend(session_ctx), ALIRO_UWB_ERR_NONE);

	EXPECT_CALL(mock_cherry, cherry_session_stop(_)).Times(0);

	// User device rejects suspension
	auto msg = build_suspend_response_message(ALIRO_UWB_RANGING_SERVICE_STATUS_REJECT);
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionRanging,
       message_handle_ranging_service_suspend_response_accepted_stops_session)
{
	// Reader requests suspension
	ExpectTransmitMessage(true);
	EXPECT_EQ(aliro_uwb_session_suspend(session_ctx), ALIRO_UWB_ERR_NONE);

	EXPECT_CALL(mock_cherry,
		    cherry_session_stop((struct cherry_session *)session_ctx->ccc_session))
		.Times(1);

	// User device responds with accept status
	auto msg = build_suspend_response_message(ALIRO_UWB_RANGING_SERVICE_STATUS_ACCEPT);
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionRanging,
       message_handle_ranging_service_suspend_response_failing_to_stop_fails)
{
	// Expect reader to send Suspend Request
	ExpectTransmitMessage(true);
	// Reader requests suspension
	EXPECT_EQ(aliro_uwb_session_suspend(session_ctx), ALIRO_UWB_ERR_NONE);

	// User device accepts it but reader fails to suspend the session and returns an error
	EXPECT_CALL(mock_cherry, cherry_session_stop(_)).WillOnce(Return(CHERRY_ERR_INTERNAL));
	EXPECT_CALL(mock_cherry, cherry_session_destroy).Times(1);

	auto msg = build_suspend_response_message(ALIRO_UWB_RANGING_SERVICE_STATUS_ACCEPT);
	// Handling the suspend response returns an error
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_INTERNAL);
	qfree(msg);
}

TEST_F(AliroUwbSessionRanging, message_handle_session_suspended_notification_stops_session)
{
	const auto msg = build_ranging_session_suspended_message();
	EXPECT_CALL(mock_cherry, cherry_session_stop).WillOnce(Return(CHERRY_ERR_NONE));
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionRanging, message_handle_session_suspended_notification_fails_when_stop_fails)
{
	const auto msg = build_ranging_session_suspended_message();
	EXPECT_CALL(mock_cherry, cherry_session_stop).WillOnce(Return(CHERRY_ERR_INTERNAL));
	EXPECT_CALL(mock_cherry, cherry_session_destroy).Times(1);
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_INTERNAL);
	qfree(msg);
}

TEST_F(AliroUwbSession, suspend_no_session)
{
	EXPECT_EQ(aliro_uwb_session_suspend(nullptr), ALIRO_UWB_ERR_INVALID_PARAMETER);
}

TEST_F(AliroUwbSessionCreated, suspend_no_ccc_session)
{
	EXPECT_EQ(aliro_uwb_session_suspend(session_ctx), ALIRO_UWB_ERR_INVALID_STATE);
}

TEST_F(AliroUwbSessionRanging, suspend_success)
{
	// Expect the transmit callback to be called once with the suspend request message.
	ExpectTransmitMessage(true);
	EXPECT_EQ(aliro_uwb_session_suspend(session_ctx), ALIRO_UWB_ERR_NONE);
}

TEST_F(AliroUwbSessionRanging, forced_suspend_no_session)
{
	EXPECT_EQ(aliro_uwb_session_forced_suspend(nullptr), ALIRO_UWB_ERR_INVALID_PARAMETER);
}

TEST_F(AliroUwbSessionCreated, forced_suspend_no_ccc_session)
{
	EXPECT_EQ(aliro_uwb_session_forced_suspend(session_ctx), ALIRO_UWB_ERR_INVALID_STATE);
}

TEST_F(AliroUwbSessionRanging, forced_suspend_success)
{
	// TODO: aliro_uwb_session_forced_suspend message transmission is not implemented
	// yet.

	EXPECT_CALL(mock_cherry, cherry_session_stop(_))
		.WillOnce([&](struct cherry_session *session) {
			EXPECT_EQ(session, (struct cherry_session *)session_ctx->ccc_session);
			return CHERRY_ERR_NONE;
		});

	EXPECT_EQ(aliro_uwb_session_forced_suspend(session_ctx), ALIRO_UWB_ERR_NONE);
}

TEST_F(AliroUwbSessionRanging, failing_to_stop_fails_force_suspend)
{
	// TODO: aliro_uwb_session_forced_suspend message transmission is not implemented
	// yet.

	EXPECT_CALL(mock_cherry, cherry_session_stop(_)).WillOnce(Return(CHERRY_ERR_INTERNAL));

	EXPECT_EQ(aliro_uwb_session_forced_suspend(session_ctx), ALIRO_UWB_ERR_INTERNAL);
}

TEST_F(AliroUwbSessionSuspendRequested, message_handle_invalid_messages_are_rejected)
{
	TestMessagesRejected("SUSPEND_REQ_SENT",
			     { InitiateRanging, M2, M4, SuspendRequest, ResumeResponse, SetupLater,
			       ResumeLater, RangingSuspended, ResumeNotification });
}

TEST_F(AliroUwbSessionSuspended, message_handle_invalid_messages_are_rejected)
{
	TestMessagesRejected("SUSPENDED", { InitiateRanging, M2, M4, SuspendRequest, ResumeResponse,
					    SetupLater, ResumeLater, RangingSuspended });
}

/* Resume tests */
TEST_F(AliroUwbSessionResumeRequested, message_handle_invalid_messages_are_rejected)
{
	TestMessagesRejected("RESUME_REQ_SENT",
			     { InitiateRanging, M2, M4, SuspendRequest, SuspendResponse, SetupLater,
			       RangingSuspended, ResumeNotification });
}

TEST_F(AliroUwbSessionResumeRequested, message_handle_resume_later_is_accepted)
{
	const auto &msg = build_resume_later_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionSuspended, message_handle_ranging_service_resume_response)
{
	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_sts_index)
		.WillOnce([&](struct cherry_ccc_session *session, uint8_t sts_index) {
			EXPECT_EQ(session, (struct cherry_ccc_session *)session_ctx->ccc_session);
			EXPECT_EQ(sts_index, 0x00);
			return CHERRY_ERR_NONE;
		});

	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_initiation_time)
		.WillOnce([&](struct cherry_ccc_session *session, int64_t uwb_time_us) {
			EXPECT_EQ(session, (struct cherry_ccc_session *)session_ctx->ccc_session);
			EXPECT_EQ(uwb_time_us, 0);
			return CHERRY_ERR_NONE;
		});

	EXPECT_CALL(mock_cherry, cherry_session_start).WillOnce([&](struct cherry_session *session) {
		EXPECT_EQ(session, (struct cherry_session *)session_ctx->ccc_session);
		return CHERRY_ERR_NONE;
	});

	// Reader sends a resume request
	ExpectTransmitMessage(true);
	EXPECT_EQ(aliro_uwb_session_resume(session_ctx), ALIRO_UWB_ERR_NONE);

	auto msg = build_resume_response_message();
	// Resume response is accepted, session must be resumed.
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionSuspended, message_handle_ranging_service_resume_response_failed_sts_index)
{
	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_sts_index)
		.WillOnce(Return(CHERRY_ERR_INTERNAL));

	// Reader sends a resume request
	ExpectTransmitMessage(true);
	EXPECT_EQ(aliro_uwb_session_resume(session_ctx), ALIRO_UWB_ERR_NONE);

	auto msg = build_resume_response_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_INTERNAL);
	qfree(msg);
}

TEST_F(AliroUwbSessionSuspended,
       message_handle_ranging_service_resume_response_failed_initiation_time)
{
	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_sts_index)
		.WillOnce(Return(CHERRY_ERR_NONE));
	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_initiation_time)
		.WillOnce(Return(CHERRY_ERR_INTERNAL));

	// Reader sends a resume request
	ExpectTransmitMessage(true);
	EXPECT_EQ(aliro_uwb_session_resume(session_ctx), ALIRO_UWB_ERR_NONE);
	auto msg = build_resume_response_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_INTERNAL);
	qfree(msg);
}

TEST_F(AliroUwbSessionSuspended,
       message_handle_ranging_service_resume_response_failed_start_session)
{
	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_sts_index)
		.WillOnce(Return(CHERRY_ERR_NONE));
	EXPECT_CALL(mock_cherry_ccc, cherry_ccc_session_set_initiation_time)
		.WillOnce(Return(CHERRY_ERR_NONE));
	// Starting the session fails
	EXPECT_CALL(mock_cherry, cherry_session_start).WillOnce(Return(CHERRY_ERR_INTERNAL));
	EXPECT_CALL(mock_cherry, cherry_session_destroy).WillOnce(Return());

	// Expect reader to send Resume Request
	ExpectTransmitMessage(true);
	// Reader triggers resume
	EXPECT_EQ(aliro_uwb_session_resume(session_ctx), ALIRO_UWB_ERR_NONE);
	auto msg = build_resume_response_message();
	// Handling the resume response returns an error because start has failed
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_INTERNAL);
	qfree(msg);
}

TEST_F(AliroUwbSessionSuspended, message_handle_notification_ranging_resume_sends_resume_request)
{
	// Expect message resume request to be sent.
	ExpectTransmitMessage(true);

	auto msg = build_ranging_resume_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionSuspended, resume_no_session)
{
	EXPECT_EQ(aliro_uwb_session_resume(nullptr), ALIRO_UWB_ERR_INVALID_PARAMETER);
}

TEST_F(AliroUwbSessionCreated, resume_no_ccc_session)
{
	EXPECT_EQ(aliro_uwb_session_resume(session_ctx), ALIRO_UWB_ERR_INVALID_STATE);
}

TEST_F(AliroUwbSessionSuspended, resume_success)
{
	// Expect the transmit callback to be called once with the Resume Request message.
	ExpectTransmitMessage(true);
	EXPECT_EQ(aliro_uwb_session_resume(session_ctx), ALIRO_UWB_ERR_NONE);
}

TEST_F(AliroUwbSessionCreated, message_handle_notification_event_busy)
{
	auto msg = build_session_busy_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, message_handle_notification_event_general_error)
{
	auto msg = build_session_general_error_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, message_handle_notification_event_reader_descriptor)
{
	auto msg = build_reader_descriptor_message();
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, message_handle_notification_event_unknown)
{
	auto msg = build_reader_descriptor_message();
	msg->data[ALIRO_HEADER_LENGTH] = 0xFF; // Unknown message ID
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, message_handle_notification_reader_status_changed)
{
	InitializeSession();

	auto msg = build_reader_status_changed_message(1, 2);
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, message_handle_notification_reader_status_ap_completed)
{
	InitializeSession();

	auto msg = build_reader_status_ap_completed_message(1, 2);
	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, message_handle_notification_unknown)
{
	InitializeSession();

	aliro_uwb_message *msg =
		(aliro_uwb_message *)qmalloc(sizeof(aliro_uwb_message) + ALIRO_HEADER_LENGTH);
	msg->len = ALIRO_HEADER_LENGTH;
	msg->data[0] = 0x02; // Protocol type (Notification)
	msg->data[1] = 0xFF; // Message Id (Unknown)
	msg->data[2] = 0x00; // Payload length 1st byte
	msg->data[3] = 0x00; // Payload length 2nd byte

	EXPECT_EQ(aliro_uwb_session_message_handle(session_ctx, msg), ALIRO_UWB_ERR_NONE);
	qfree(msg);
}

TEST_F(AliroUwbSessionCreated, ccc_event_session_status)
{
	InitializeSession();

	struct cherry_ccc_event *event =
		(struct cherry_ccc_event *)qmalloc(sizeof(struct cherry_ccc_event));
	event->type = CHERRY_CCC_EVENT_TYPE_SESSION_STATUS;
	event->data.status = (struct cherry_ccc_session_event_session_status *)qmalloc(
		sizeof(struct cherry_ccc_session_event_session_status));

	SendCccEvent(event);
}

TEST_F(AliroUwbSessionCreated, ccc_event_session_error)
{
	InitializeSession();

	std::vector<uint8_t> expected_msg = {
		0x02, // Protocol type (Notification)
		0x00, // Message Id (Event)
		0x00, 0x03, // Payload length 2 bytes
		0x01, // Attribute Id (General Error)
		0x01, // Payload length
		0x00, // Unknown error code
	};

	EXPECT_CALL(mock_aliro_uwb_adapter_transmit_cb, Call(_, session_ctx, this, false))
		.WillOnce([&](struct aliro_uwb_message *message, struct aliro_uwb_session *session,
			      void *user_data, bool timeout) {
			EXPECT_EQ(session, session_ctx);
			EXPECT_EQ(user_data, this);
			EXPECT_FALSE(timeout);
			EXPECT_EQ(std::vector<uint8_t>(message->data, message->data + message->len),
				  expected_msg);
		});

	struct cherry_ccc_event *event =
		(struct cherry_ccc_event *)qmalloc(sizeof(struct cherry_ccc_event));
	event->type = CHERRY_CCC_EVENT_TYPE_SESSION_ERROR;
	event->data.error = (struct cherry_ccc_session_event_error *)qmalloc(
		sizeof(struct cherry_ccc_session_event_error));

	SendCccEvent(event);
}

TEST_F(AliroUwbSessionCreated, ccc_event_session_controller_report)
{
	InitializeSession();

	struct cherry_ccc_event *event =
		(struct cherry_ccc_event *)qmalloc(sizeof(struct cherry_ccc_event));
	event->type = CHERRY_CCC_EVENT_TYPE_SESSION_CONTROLLER_REPORT;
	event->data.controller_report = (struct cherry_ccc_controller_session_report *)qmalloc(
		sizeof(struct cherry_ccc_controller_session_report));

	SendCccEvent(event);
}

TEST_F(AliroUwbSessionCreated, ccc_event_session_controlee_report)
{
	InitializeSession();

	struct cherry_ccc_event *event =
		(struct cherry_ccc_event *)qmalloc(sizeof(struct cherry_ccc_event));
	event->type = CHERRY_CCC_EVENT_TYPE_SESSION_CONTROLEE_REPORT;
	event->data.controlee_report = (struct cherry_ccc_controlee_session_report *)qmalloc(
		sizeof(struct cherry_ccc_controlee_session_report));

	SendCccEvent(event);
}

TEST_F(AliroUwbSessionCreated, ccc_event_diagnostics_is_forwarded)
{
	InitializeSession();

	struct cherry_common_diag_report *diags = (struct cherry_common_diag_report *)qmalloc(
		sizeof(struct cherry_common_diag_report));

	struct cherry_ccc_event *event =
		(struct cherry_ccc_event *)qmalloc(sizeof(struct cherry_ccc_event));

	event->session = session_ctx->ccc_session;
	event->type = CHERRY_CCC_EVENT_TYPE_SESSION_DIAGNOSTIC_REPORT;
	event->data.diagnostics = diags;

	EXPECT_CALL(mock_aliro_uwb_session_event_cb, Call)
		.WillOnce([&](struct aliro_uwb_session_event *e, void *) {
			EXPECT_EQ(e->type, ALIRO_UWB_SESSION_EVENT_TYPE_SESSION_DIAGNOSTIC_REPORT);
			EXPECT_EQ(e->session, session_ctx);
			EXPECT_EQ(e->data.diagnostics, diags);
		});

	ccc_cb(event, session_ctx);
}

TEST_F(AliroUwbSessionCreated, ccc_event_unknown)
{
	InitializeSession();

	struct cherry_ccc_event *event =
		(struct cherry_ccc_event *)qmalloc(sizeof(struct cherry_ccc_event));
	event->type = (cherry_ccc_event_type)0xFF; // Unknown event type

	SendCccEvent(event, false);

	// Free the untransmitted event
	qfree(event);
}
