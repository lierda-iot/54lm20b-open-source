/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <aliro_uwb_adapter/aliro_uwb_adapter.h>
#include <aliro_uwb_adapter/aliro_uwb_session.h>
#include <cherry/cherry.h>
#include <cherry/cherry_ccc.h>
#ifdef ALIRO_VENDOR1_EXTENSION
#include "aliro_uwb_vendor1_private.h"
#endif

struct aliro_uwb_adapter {
	struct cherry *cherry_ctx;
	struct aliro_uwb_adapter_reader_config *config;
	struct cherry_ccc_capabilities ccc_caps;
	uint8_t min_ran_multiplier;
	struct cherry_common_diag_cfg *diag_config;
};

/**
 * enum aliro_uwb_session_state - State of the Aliro UWB session
 * driven by the BLE messages. This represents the last message sent
 * or received for a session.
 */
enum aliro_uwb_session_state {
	/**
	 * @ALIRO_UWB_SESSION_STATE_CREATED: Session has been created,
	 * no message has been sent/received yet.
	 */
	CREATED,
	/**
	 * @ALIRO_UWB_SESSION_STATE_M1_SENT: Session has received Initiate Ranging Session
	 * and sent M1 message in response.
	 */
	M1_SENT,
	/**
	 * @ALIRO_UWB_SESSION_STATE_M3_SENT: Session has received M2 message
	 * and sent M3 message in response.
	 */
	M3_SENT,
	/**
	 * @ALIRO_UWB_SESSION_STATE_RANGING: Session is currently ranging from the
	 * BLE point of view i.e M4 was accepted and no suspension is in progress.
	 */
	RANGING,
	/**
	 * @ALIRO_UWB_SESSION_STATE_SUSPEND_REQ_SENT: Session has sent a Suspend Request
	 * message.
	 */
	SUSPEND_REQ_SENT,
	/**
	 * @ALIRO_UWB_SESSION_STATE_SUSPENDED: Session has been suspended, either from
	 * receiving a Suspend Response or from a force-suspend.
	 */
	SUSPENDED,
	/**
	 * @ALIRO_UWB_SESSION_STATE_RESUME_REQ_SENT: Session has been resumed from a
	 * Resume Response.
	 */
	RESUME_REQ_SENT
};

struct aliro_uwb_session {
	struct aliro_uwb_adapter *aliro_ctx;
	aliro_uwb_session_cb_t callback;
	aliro_uwb_adapter_transmit_message_t transmit;
	void *user_data;
	uint32_t session_id;
	uint8_t *ursk;
	int64_t time_offset;
	uint16_t selected_protocol_version;
	struct cherry_ccc_session *ccc_session;
	struct cherry_ccc_aliro_session_config ccc_aliro_config;
	enum aliro_uwb_session_state state;
#ifdef ALIRO_VENDOR1_EXTENSION
	struct vendor1_ccc_config vendor1_ccc_config;
#endif
};

enum aliro_uwb_err cherry_err_to_aliro(enum cherry_err err);
enum aliro_uwb_err aliro_uwb_session_init(struct aliro_uwb_session *session);
enum aliro_uwb_err aliro_uwb_session_stop(struct aliro_uwb_session *session);
enum aliro_uwb_err aliro_uwb_session_start(struct aliro_uwb_session *session);
