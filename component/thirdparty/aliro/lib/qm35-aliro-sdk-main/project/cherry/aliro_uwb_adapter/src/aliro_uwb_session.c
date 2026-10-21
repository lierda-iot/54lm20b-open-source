/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "aliro_log.h"
#include "aliro_uwb_adapter_private.h"
#include "aliro_uwb_msg.h"
#include "aliro_uwb_msg_spec.h"

#include <aliro_uwb_adapter/aliro_uwb_session.h>
#include <qmalloc.h>
#include <qsemaphore.h>

#define ALIRO_UWB_URSK_SIZE 32

#ifdef ALIRO_VENDOR1_EXTENSION
extern void aliro_uwb_vendor1_init_extension(struct aliro_uwb_session *session);
enum cherry_err aliro_uwb_vendor1_init_session(const struct aliro_uwb_session *session);
#endif

static enum aliro_uwb_err aliro_uwb_session_error(struct aliro_uwb_session *session)
{
	struct aliro_uwb_message *message = NULL;

	/*
	 * This function notifies an error on the given UWB session. It builds a general error
	 * message and transmits it.
	 */

	if (!session) {
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	}

	message = aliro_uwb_msg_build_general_error(session,
						    ALIRO_UWB_NOTIFICATION_GENERAL_ERROR_UNKNOWN);
	if (!message)
		return ALIRO_UWB_ERR_INTERNAL;

	session->transmit(message, session, session->user_data, false);

	return ALIRO_UWB_ERR_NONE;
}

static void aliro_ccc_cb(struct cherry_ccc_event *event, void *user_data)
{
	struct aliro_uwb_session *session = (struct aliro_uwb_session *)user_data;
	struct aliro_uwb_session_event *aliro_event =
		(struct aliro_uwb_session_event *)qmalloc(sizeof(struct aliro_uwb_session_event));
	aliro_uwb_session_cb_t callback = session->callback;
	void *data = session->user_data;

	if (!aliro_event) {
		QLOGE("%s: can not alloc event.", __func__);
		return;
	}

	aliro_event->session = session;

	switch (event->type) {
	case CHERRY_CCC_EVENT_TYPE_SESSION_STATUS:
		aliro_event->type = ALIRO_UWB_SESSION_EVENT_TYPE_SESSION_STATUS;
		aliro_event->data.status = event->data.status;
		break;
	case CHERRY_CCC_EVENT_TYPE_SESSION_ERROR:
		aliro_event->type = ALIRO_UWB_SESSION_EVENT_TYPE_SESSION_ERROR;
		aliro_event->data.error = event->data.error;
		break;
	case CHERRY_CCC_EVENT_TYPE_SESSION_CONTROLLER_REPORT:
		aliro_event->type = ALIRO_UWB_SESSION_EVENT_TYPE_SESSION_CONTROLLER_REPORT;
		aliro_event->data.controller_report = event->data.controller_report;
		break;
	case CHERRY_CCC_EVENT_TYPE_SESSION_CONTROLEE_REPORT:
		aliro_event->type = ALIRO_UWB_SESSION_EVENT_TYPE_SESSION_CONTROLEE_REPORT;
		aliro_event->data.controlee_report = event->data.controlee_report;
		break;
	case CHERRY_CCC_EVENT_TYPE_SESSION_DIAGNOSTIC_REPORT:
		aliro_event->type = ALIRO_UWB_SESSION_EVENT_TYPE_SESSION_DIAGNOSTIC_REPORT;
		aliro_event->data.diagnostics = event->data.diagnostics;
		break;
	default:
		QLOGI("%s: unknow event type %u.", __func__, event->type);
		qfree(aliro_event);
		return;
	}

	aliro_event->cherry_event = event;

	if (event->type == CHERRY_CCC_EVENT_TYPE_SESSION_ERROR)
		aliro_uwb_session_error(session);

	if (event->type == CHERRY_CCC_EVENT_TYPE_SESSION_STATUS &&
	    event->data.status->session_state == CHERRY_CCC_SESSION_STATE_DEINIT)
		qfree(session);

	callback(aliro_event, data);
}

static void aliro_uwb_session_close(struct aliro_uwb_session *session)
{
	if (session->ccc_session) {
		/*
		 * session pointer if free in aliro_ccc_cb() since
		 * callback and user_data have to be available for the DEINIT event.
		 */
		cherry_ccc_session_destroy(session->ccc_session);
	} else
		qfree(session);
}

enum aliro_uwb_err aliro_uwb_session_init(struct aliro_uwb_session *session)
{
	enum cherry_err err;
	struct cherry *cherry_ctx;
	struct aliro_uwb_adapter_reader_config *reader_config;

	if (!session) {
		QLOGE("%s: invalid parameters.", __func__);
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	}

	cherry_ctx = session->aliro_ctx->cherry_ctx;
	session->ccc_session = cherry_ccc_session_create_aliro_responder(
		cherry_ctx, aliro_ccc_cb, session, &session->ccc_aliro_config);
	if (!session->ccc_session) {
		QLOGE("cherry_ccc_session_create_aliro_responder failed.");
		return ALIRO_UWB_ERR_INTERNAL;
	}

	if (session->ursk) {
		err = cherry_ccc_session_set_ursk(session->ccc_session, session->ursk);
		if (err) {
			QLOGE(" cherry_ccc_session_set_ursk failed with error %d.", err);
			goto err;
		}
	}

	if (session->selected_protocol_version) {
		err = cherry_ccc_session_set_protocol_version(session->ccc_session,
							      session->selected_protocol_version);
		if (err) {
			QLOGE(" cherry_ccc_session_set_protocol_version failed with error %d.",
			      err);
			goto err;
		}
	}

	reader_config = session->aliro_ctx->config;
	if (reader_config->r1_antennas[0] || reader_config->r1_antennas[1]) {
		err = cherry_ccc_session_set_antennas(session->ccc_session,
						      reader_config->r1_antennas[0],
						      reader_config->r1_antennas[1]);
		if (err) {
			QLOGE("cherry_ccc_session_set_antennas failed with error %d.", err);
			goto err;
		}
	}

	if (reader_config->r2_antennas[0] || reader_config->r2_antennas[1]) {
		err = cherry_ccc_session_set_round2_antennas(session->ccc_session,
							     reader_config->r2_antennas[0],
							     reader_config->r2_antennas[1]);
		if (err) {
			QLOGE("cherry_ccc_session_set_round2_antennas failed with error %d.", err);
			goto err;
		}
	}

	if (session->aliro_ctx->diag_config) {
		err = cherry_ccc_session_set_diagnostics(session->ccc_session,
							 *session->aliro_ctx->diag_config);
		if (err) {
			QLOGE("cherry_ccc_session_set_diagnostics failed with error %d.", err);
			goto err;
		}
	}

#ifdef ALIRO_VENDOR1_EXTENSION
	err = aliro_uwb_vendor1_init_session(session);
	if (err) {
		goto err;
	}
#endif

	err = cherry_ccc_session_start(session->ccc_session);
	if (err) {
		QLOGE("cherry_ccc_session_start failed with error %d.", err);
		goto err;
	}

	return ALIRO_UWB_ERR_NONE;

err:
	aliro_uwb_session_close(session);
	return cherry_err_to_aliro(err);
}

enum aliro_uwb_err aliro_uwb_session_start(struct aliro_uwb_session *session)
{
	enum cherry_err err;

	if (!session) {
		QLOGE("%s: invalid parameters.", __func__);
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	}
	err = cherry_ccc_session_start(session->ccc_session);
	if (err) {
		QLOGE("cherry_ccc_session_stop failed with error %d.", err);
		aliro_uwb_session_close(session);
		return cherry_err_to_aliro(err);
	}

	return ALIRO_UWB_ERR_NONE;
}

enum aliro_uwb_err aliro_uwb_session_stop(struct aliro_uwb_session *session)
{
	enum cherry_err err;

	if (!session) {
		QLOGE("%s: invalid parameters.", __func__);
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	}

	err = cherry_ccc_session_stop(session->ccc_session);
	if (err) {
		QLOGE("cherry_ccc_session_stop failed with error %d.", err);
		aliro_uwb_session_close(session);
		return cherry_err_to_aliro(err);
	}

	session->state = SUSPENDED;
	return ALIRO_UWB_ERR_NONE;
}

struct aliro_uwb_session *aliro_uwb_session_create(struct aliro_uwb_adapter *aliro_ctx,
						   uint32_t session_id,
						   aliro_uwb_session_cb_t callback,
						   aliro_uwb_adapter_transmit_message_t transmit,
						   void *user_data)

{
	struct aliro_uwb_session *session;

	if (!aliro_ctx || !transmit || !callback)
		return NULL;

	session = qmalloc(sizeof(struct aliro_uwb_session));
	if (!session)
		return NULL;

	session->aliro_ctx = aliro_ctx;
	session->session_id = session_id;
	session->callback = callback;
	session->transmit = transmit;
	session->user_data = user_data;
	session->ccc_session = NULL;
	session->ursk = NULL;
	session->time_offset = 0;

#ifdef ALIRO_VENDOR1_EXTENSION
	aliro_uwb_vendor1_init_extension(session);
#endif

	session->state = CREATED;

	QLOGI("Aliro session created.");

	return session;
}

void aliro_uwb_session_destroy(struct aliro_uwb_session *session)
{
	if (!session)
		return;

	if (session->ursk)
		qfree(session->ursk);

	aliro_uwb_session_close(session);
}

void aliro_uwb_session_message_free(struct aliro_uwb_message *message)
{
	aliro_uwb_msg_free(message);
}

void aliro_uwb_session_event_free(struct aliro_uwb_session_event *event)
{
	if (!event)
		return;

	if (event->cherry_event)
		cherry_ccc_event_free(event->cherry_event);

	qfree(event);
}

enum aliro_uwb_err aliro_uwb_session_set_ursk(struct aliro_uwb_session *session,
					      const uint8_t *ursk)
{
	if (!session || !ursk) {
		QLOGE("%s: invalid parameters.", __func__);
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	}

	session->ursk = (uint8_t *)qmalloc(ALIRO_UWB_URSK_SIZE);
	if (!session->ursk) {
		QLOGE("%s: can not allocate memory for ursk.", __func__);
		return ALIRO_UWB_ERR_INTERNAL;
	}

	memcpy(session->ursk, ursk, ALIRO_UWB_URSK_SIZE);

	return ALIRO_UWB_ERR_NONE;
}

enum aliro_uwb_err aliro_uwb_session_set_protocol_version(struct aliro_uwb_session *session,
							  uint16_t selected_protocol_version)
{
	if (!session) {
		QLOGE("%s: invalid parameters.", __func__);
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	}

	session->selected_protocol_version = selected_protocol_version;
	return ALIRO_UWB_ERR_NONE;
}

enum aliro_uwb_err aliro_uwb_session_init_setup(struct aliro_uwb_session *session)
{
	struct aliro_uwb_message *m1_message = NULL;

	/*
	 * The session must be created before starting its setup. This create the first Aliro UWB
	 * setup message called M1 and returns it to the caller. This M1 message must be sent over
	 * BLE to the user device.
	 */
	if (!session) {
		QLOGE("%s: invalid parameters.", __func__);
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	}

	if (session->state != CREATED) {
		QLOGE("Session cannot be initialized from state: %u", session->state);
		return ALIRO_UWB_ERR_INVALID_STATE;
	}

	/*
	 * All session->ccc_aliro_config fields excepted session_id
	 * will be filled during messages' exchange.
	 */
	session->ccc_aliro_config.session_id = session->session_id;

	QLOGI("Prepare ALIRO_UWB_MESSAGE_SETUP_M1");

	m1_message = aliro_uwb_msg_build_m1(session);
	if (!m1_message)
		return ALIRO_UWB_ERR_INTERNAL;

	session->transmit(m1_message, session, session->user_data, true);
	session->state = M1_SENT;

	return ALIRO_UWB_ERR_NONE;
}

enum aliro_uwb_err aliro_uwb_session_set_time_offset(struct aliro_uwb_session *session,
						     int64_t time_offset)
{
	if (!session) {
		QLOGE("%s: invalid parameters.", __func__);
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	}

	session->time_offset = time_offset;
	return ALIRO_UWB_ERR_NONE;
}

enum aliro_uwb_err aliro_uwb_session_message_handle(struct aliro_uwb_session *session,
						    struct aliro_uwb_message *message)
{
	uint8_t protocol_header;
	uint16_t payload_length;
	/*
	 * Process the incoming message and take the appropriate action. This function
	 * may return a message to be sent back to the user device. The caller is responsible to
	 * send the response message over BLE.
	 *
	 * In case of error, the session callback is called with the error event including an error
	 * code.
	 */

	if (!session || !message) {
		QLOGE("%s: invalid parameters.", __func__);
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	}

	if (message->len < ALIRO_HEADER_LENGTH) {
		QLOGE("%s: message malformed.", __func__);
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	protocol_header = aliro_uwb_msg_get_protocol_header(message->data);

	payload_length = aliro_uwb_msg_get_payload_length(message->data);
	if (payload_length != (message->len - ALIRO_HEADER_LENGTH)) {
		QLOGE("%s: invalid message length [%lu] or payload length [%u].", __func__,
		      message->len, payload_length);
		return ALIRO_UWB_ERR_MSG_MALFORMED;
	}

	switch (protocol_header) {
	case ALIRO_UWB_PROTOCOL_TYPE_UWB_RANGING_SERVICE:
		return aliro_uwb_msg_process_ranging(session, message);
	case ALIRO_UWB_PROTOCOL_TYPE_NOTIFICATION:
		return aliro_uwb_msg_process_notification(session, message);
	default:
		QLOGI("%s: protocol header [%u] not supported.", __func__, protocol_header);
		/* TODO: call cb with error. */
		return ALIRO_UWB_ERR_MESSAGE_UNSUPPORTED;
	}

	return ALIRO_UWB_ERR_NONE;
}

enum aliro_uwb_err aliro_uwb_session_suspend(struct aliro_uwb_session *session)
{
	struct aliro_uwb_message *suspend_request_message = NULL;

	/*
	 * This function prepare a suspend message for the specified UWB session. This message must
	 * be sent over BLE by the caller to the other Aliro device. Which will reply with a suspend
	 * response message containing a status. According to the status, the session will be
	 * suspend or not by the aliro_uwb_session_message_handle() which will handle it.
	 */

	if (!session)
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	if (!session->ccc_session)
		return ALIRO_UWB_ERR_INVALID_STATE;

	if (session->state != RANGING) {
		QLOGE("Session cannot be suspended from state: %u", session->state);
		return ALIRO_UWB_ERR_INVALID_STATE;
	}

	QLOGI("Prepare ALIRO_UWB_MESSAGE_SUSPEND_REQUEST");

	suspend_request_message = aliro_uwb_msg_build_suspend_resume_request(session, true);
	if (!suspend_request_message)
		return ALIRO_UWB_ERR_INTERNAL;

	session->transmit(suspend_request_message, session, session->user_data, true);
	session->state = SUSPEND_REQ_SENT;

	return ALIRO_UWB_ERR_NONE;
}

enum aliro_uwb_err aliro_uwb_session_forced_suspend(struct aliro_uwb_session *session)
{
	enum cherry_err err;

	if (!session)
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	if (!session->ccc_session)
		return ALIRO_UWB_ERR_INVALID_STATE;

	/* This function suspend the UWB ranging and notify the peer device the session has been
	 * suspened. */
	err = cherry_ccc_session_stop(session->ccc_session);

	if (err == CHERRY_ERR_NONE) {
		session->state = SUSPENDED;
	}

	/* TODO: Send notification. */

	return cherry_err_to_aliro(err);
}

enum aliro_uwb_err aliro_uwb_session_resume(struct aliro_uwb_session *session)
{
	struct aliro_uwb_message *resume_request_message = NULL;

	/*
	 * This function prepare a resume message for the specified UWB session. This message must
	 * be sent over BLE by the caller to the other Aliro device. Which will reply with a resume
	 * response message containing a status. According to the status, the session will be
	 * suspend or not by the aliro_uwb_session_message_handle() which will handle it.
	 */

	if (!session)
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	if (!session->ccc_session)
		return ALIRO_UWB_ERR_INVALID_STATE;

	if (session->state != SUSPENDED) {
		QLOGE("Session cannot be resumed from state: %u", session->state);
		return ALIRO_UWB_ERR_INVALID_STATE;
	}

	QLOGI("Prepare ALIRO_UWB_MESSAGE_RESUME_REQUEST");

	resume_request_message = aliro_uwb_msg_build_suspend_resume_request(session, false);
	if (!resume_request_message)
		return ALIRO_UWB_ERR_INTERNAL;

	session->transmit(resume_request_message, session, session->user_data, true);
	session->state = RESUME_REQ_SENT;

	return ALIRO_UWB_ERR_NONE;
}
