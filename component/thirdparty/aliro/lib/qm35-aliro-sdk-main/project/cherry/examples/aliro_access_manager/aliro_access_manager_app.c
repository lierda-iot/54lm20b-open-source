/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#define LOG_TAG "aliro_access_manager_app"

#define SESSION_RUN_TIME_MS 1000

#include "aliro_access_manager_app.h"

#include "aliro_access_manager_app_params.h"
#include "ble_messages.h"

#include <aliro_uwb_adapter/aliro_uwb_adapter.h>
#include <aliro_uwb_adapter/aliro_uwb_session.h>

#ifdef CONFIG_CHERRY_CALIB_FOLDER
#include <cherry/cherry_calib_folder.h>
#endif

#include <errno.h>
#include <qmalloc.h>
#include <qsemaphore.h>
#include <util_calib_qm357_sip.h>
#include <util_calib_qm35822.h>
#include <util_calib_qm35825.h>
#include <util_calib_soc.h>
#include <util_dump.h>
#include <util_log.h>

/*
 * In this example Reader device is created (Aliro adapter and a Aliro session).
 * A User device is emulated to simulate the message exchange between the
 * UWB and the BLE.
 */

struct aliro_access_manager_app_ctx {
	struct cherry *cherry_ctx;
	struct cherry_core_event *capabilities_event;
	struct qsemaphore *wait_sem;
	bool core_error;
};

/*
 * Core processing.
 */

static void core_cb(struct cherry_core_event *event, void *user_data)
{
	struct aliro_access_manager_app_ctx *aliro_access_manager_app_ctx =
		user_data;

	util_dump_core_event(event);

	switch (event->type) {
	case CHERRY_CORE_EVENT_TYPE_ERROR:
		aliro_access_manager_app_ctx->core_error = true;
		break;
	case CHERRY_CORE_EVENT_TYPE_DEVICE_CAPS:
		if (event->data.device_caps->status_err == CHERRY_ERR_NONE) {
			QLOGI("CCC capabilities successfully received.");
			aliro_access_manager_app_ctx->capabilities_event =
				event;
			/* Return now to keep event allocated. It will be freed after creating aliro uwb adapter */
			return;
		} else
			aliro_access_manager_app_ctx->core_error = true;
		break;
	default:
		break;
	}
	/* Free allocated event. */
	cherry_core_event_free(event);
}

static void
close_cherry(struct aliro_access_manager_app_ctx *aliro_access_manager_app_ctx)
{
	if (aliro_access_manager_app_ctx->capabilities_event)
		cherry_core_event_free(
			aliro_access_manager_app_ctx->capabilities_event);

	cherry_destroy_sync(aliro_access_manager_app_ctx->cherry_ctx);
}

static bool
init_cherry(struct aliro_access_manager_app_ctx *aliro_access_manager_app_ctx,
	    const char *device, enum cherry_log_level log_level,
	    const struct cherry_calib *calib)
{
	enum cherry_err err;

	aliro_access_manager_app_ctx->cherry_ctx =
		cherry_create(device, &core_cb, aliro_access_manager_app_ctx);
	if (!aliro_access_manager_app_ctx->cherry_ctx) {
		QLOGE("cherry_create failed !");
		return false;
	}

	if ((err = cherry_set_log_level(
		     aliro_access_manager_app_ctx->cherry_ctx, log_level,
		     CHERRY_LOG_MODULE_ALL)) != CHERRY_ERR_NONE) {
		QLOGE("cherry_set_log_level has failed (err = %d)", err);
		goto err;
	}

	if (calib) {
		if ((err = cherry_set_calib(
			     aliro_access_manager_app_ctx->cherry_ctx,
			     calib)) != CHERRY_ERR_NONE) {
			QLOGE("cherry_set_calib_keys failed with error %d",
			      err);
			goto err;
		}
	}

	if ((err = cherry_get_device_capabilities(
		     aliro_access_manager_app_ctx->cherry_ctx)) !=
	    CHERRY_ERR_NONE) {
		QLOGE("cherry_get_device_capabilities failed with error %d",
		      err);
		goto err;
	}

	while (!aliro_access_manager_app_ctx->capabilities_event &&
	       !aliro_access_manager_app_ctx->core_error)
		qsemaphore_take(aliro_access_manager_app_ctx->wait_sem, 100);

	return true;
err:
	close_cherry(aliro_access_manager_app_ctx);
	return false;
}

const char *aliro_state_to_str(enum cherry_ccc_session_state state)
{
	switch (state) {
	case CHERRY_CCC_SESSION_STATE_INIT:
		return "INIT";
	case CHERRY_CCC_SESSION_STATE_DEINIT:
		return "DEINIT";
	case CHERRY_CCC_SESSION_STATE_ACTIVE:
		return "ACTIVE";
	case CHERRY_CCC_SESSION_STATE_IDLE:
		return "IDLE";
	}
	return "UNKNOWN";
}

const char *aliro_reason_to_str(enum cherry_ccc_state_change_reason reason)
{
	switch (reason) {
	case CHERRY_CCC_STATE_CHANGE_REASON_MGMT_CMD:
		return "MNGT CMD";
	case CHERRY_CCC_STATE_CHANGE_REASON_UNKNOWN:
		return "UNKNOWN";
	case CHERRY_CCC_STATE_CHANGE_REASON_FORCE_STOPPED:
		return "FORCE STOPPED";
	}
	return "UNKNOWN";
}

static void aliro_dump_controlee_range_report(
	const struct cherry_ccc_session_controlee_measurements *cur_meas)
{
	QLOGI("\tReport OK");
	QLOGI("\tSlot index of the measurement: %u", cur_meas->slot_index);
	QLOGI("\tNext ranging round index: %u", cur_meas->rr_index);
	QLOGI("\tSTS index of the final frame: %lu", cur_meas->sts_index);
	QLOGI("\tDistance in cm: %u", cur_meas->distance_cm);
	QLOGI("\tRanging timestamp uncertainty of controlee (FOM): %u",
	      cur_meas->uncertainty_anchor);
	QLOGI("\tRanging timestamp uncertainty of controller (FOM): %u",
	      cur_meas->uncertainty_initiator);
	if (cur_meas->ranging_round == 0) {
		QLOGI("\tFirst ranging round");
	} else if (cur_meas->ranging_round == 1) {
		QLOGI("\tSecond ranging round");
	}
}

static void aliro_dump_controller_range_report(
	const struct cherry_ccc_session_controller_measurements *cur_meas)
{
	QLOGI("\tReport OK");
	QLOGI("\tSlot index of the measurement: %u", cur_meas->slot_index);
	QLOGI("\tNext ranging round index: %u", cur_meas->rr_index);
	QLOGI("\tSTS index of the final frame: %lu", cur_meas->sts_index);
	if (cur_meas->ranging_round == 0) {
		QLOGI("\tFirst ranging round");
	} else if (cur_meas->ranging_round == 1) {
		QLOGI("\tSecond ranging round");
	}
}

static const char *
aliro_frame_status_to_str(enum cherry_common_frame_status status)
{
	switch (status) {
	case CHERRY_COMMON_FRAME_STATUS_OK:
		return "OK";
	case CHERRY_COMMON_FRAME_STATUS_TX_FAILED:
		return "TX FAILED";
	case CHERRY_COMMON_FRAME_STATUS_RX_TIMEOUT:
		return "RX TIMEOUT";
	case CHERRY_COMMON_FRAME_STATUS_RX_PHY_DEC_FAILED:
		return "RX PHY DEC FAILED";
	case CHERRY_COMMON_FRAME_STATUS_RX_PHY_TOA_FAILED:
		return "RX PHY TOA FAILED";
	case CHERRY_COMMON_FRAME_STATUS_RX_PHY_STS_FAILED:
		return "RX PHY STS FAILED";
	case CHERRY_COMMON_FRAME_STATUS_RX_MAC_DEC_FAILED:
		return "RX MAC DEC FAILED";
	case CHERRY_COMMON_FRAME_STATUS_RX_MAC_IE_DEC_FAILED:
		return "RX MAC IE DEC FAILED";
	case CHERRY_COMMON_FRAME_STATUS_RX_MAC_IE_MISSING:
		return "RX MAC IE MISSING";
	default:
		break;
	}
	return "UNKNOWN";
}

/* Aliro notification callback and message transmission. */
static void aliro_uwb_session_cb(struct aliro_uwb_session_event *event,
				 void *user_data)
{
	switch (event->type) {
	case ALIRO_UWB_SESSION_EVENT_TYPE_SESSION_STATUS:
		QLOGD("Aliro status changed: %s",
		      aliro_state_to_str(event->data.status->session_state));
		QLOGD("Change reason: %s",
		      aliro_reason_to_str(event->data.status->reason_code));
		break;
	case ALIRO_UWB_SESSION_EVENT_TYPE_SESSION_ERROR:
		QLOGD("Error Aliro event: %s",
		      cherry_err_str(event->data.error->status_err));
		break;
	case ALIRO_UWB_SESSION_EVENT_TYPE_SESSION_CONTROLLER_REPORT: {
		const struct cherry_ccc_controller_session_report *results =
			event->data.controller_report;
		QLOGI("Controller report:");
		QLOGI("Session sequence counter: %u", results->sequence_number);
		if (results->n_measurements) {
			const struct cherry_ccc_session_controller_measurements
				*cur_meas = results->measurements;
			while (cur_meas) {
				if (!cur_meas->frame_status) {
					aliro_dump_controller_range_report(
						cur_meas);
				} else {
					QLOGI("\tReport error detected with error status: %s on slot index %u.",
					      aliro_frame_status_to_str(
						      cur_meas->frame_status),
					      cur_meas->slot_index);
				}
				cur_meas = cur_meas->next;
			}
		}
		break;
	}
	case ALIRO_UWB_SESSION_EVENT_TYPE_SESSION_CONTROLEE_REPORT: {
		const struct cherry_ccc_controlee_session_report *results =
			event->data.controlee_report;
		QLOGI("Controlee report:");
		QLOGI("Session sequence counter: %u", results->sequence_number);
		if (results->n_measurements) {
			const struct cherry_ccc_session_controlee_measurements
				*cur_meas = results->measurements;
			while (cur_meas) {
				if (!cur_meas->frame_status) {
					aliro_dump_controlee_range_report(
						cur_meas);
				} else {
					QLOGI("\tReport error detected with error status: %s on slot index %u.",
					      aliro_frame_status_to_str(
						      cur_meas->frame_status),
					      cur_meas->slot_index);
				}
				cur_meas = cur_meas->next;
			}
		}
		break;
	}
	case ALIRO_UWB_SESSION_EVENT_TYPE_SESSION_DIAGNOSTIC_REPORT: {
		const struct cherry_common_diag_report *diag_report =
			event->data.diagnostics;
		QLOGI("Diagnostic report received:");
		util_dump_diagnostic(diag_report);
		break;
	}

	default:
		QLOGI("%s: unknow event type %u.", __func__, event->type);
		break;
	}

	/* Free the consumed event.*/
	aliro_uwb_session_event_free(event);
}

static void
aliro_uwb_adapter_transmit_message(struct aliro_uwb_message *message,
				   struct aliro_uwb_session *session_ctx,
				   void *user_data, bool timeout)
{
	aliro_dump_message(message);

	/* Free the consumed message.*/
	aliro_uwb_session_message_free(message);
}

static inline uint8_t
build_chaps_per_slot_bitmask(uint8_t number_chaps_per_slot)
{
	switch (number_chaps_per_slot) {
	case 3:
		return 0x7F;
	case 4:
		return 0x7E;
	case 6:
		return 0x7C;
	case 8:
		return 0x78;
	case 9:
		return 0x70;
	case 12:
		return 0x60;
	case 24:
		return 0x40;
	default:
		return 0x7C;
	}
}

static int do_aliro(struct app_aliro_access_manager_parameter *params)
{
	int ret = 0;
	struct aliro_access_manager_app_ctx aliro_access_manager_app_ctx;
	const struct cherry_calib *calib = NULL;
	struct aliro_uwb_adapter *aliro_ctx;
	struct aliro_uwb_adapter_reader_config reader_config = {
		.min_ran_multiplier = params->minimum_ran_multiplier,
		/* At least one configuration using the default sequence must be supported
		by the reader. Use the params->hopping_config as the preferred hopping config
		but always keep continuous default as a fallback. */
		.preferred_hopping_configs = {
			.configs = { params->hopping_config, ALIRO_HOPPING_CONFIG_CONTINUOUS_DEFAULT },
			.count = 2,
		},
		.mac_mode = params->mac_mode,
	};
	struct aliro_uwb_session *session_ctx;
	struct aliro_uwb_message *m2_message = NULL;
	struct aliro_uwb_message *m4_message = NULL;
	struct aliro_uwb_message *suspend_message = NULL;
	struct aliro_uwb_message *resume_message = NULL;
	struct aliro_uwb_message *user_suspend_message = NULL;
	struct aliro_uwb_message *initiate_ranging_session_message = NULL;

	uint8_t ursk[32] = { 0x30, 0x31, 0x30, 0x32, 0x30, 0x33, 0x30, 0x34,
			     0x30, 0x35, 0x30, 0x36, 0x30, 0x37, 0x30, 0x38,
			     0x30, 0x39, 0x31, 0x30, 0x31, 0x31, 0x31, 0x32,
			     0x31, 0x33, 0x31, 0x34, 0x31, 0x35, 0x31, 0x36 };

	uint32_t user_device_sync_code_index_bitmask = 0x00000F00;
	uint8_t user_device_hopping_config_bitmask = 0xF0;

	const struct cherry_common_diag_cfg diag_config = {
		.aoa = true,
	};

	/*
	 * Manage calibration.
	 */

#ifdef CONFIG_CHERRY_CALIB_FOLDER
	/* Load a calibration file with or without Country Code (optional) */
	if (params->config_path != NULL) {
		if (params->calib_nb != 0) {
			QLOGW("Calibration file SIP or SOC has been ignored "
			      "(use given calibration file)");
		}
		calib = cherry_calib_folder_load(params->config_path,
						 params->country_code);
		if (calib == NULL) {
			QLOGE("Failed to load calibration file");
			ret = -EINVAL;
			goto error_calib;
		} else {
			QLOGI("Calibration file loaded successfully !");
		}
	} else {
#endif
		/* Only QM35825 is supported. */
		calib = &util_calib_qm35825;
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	}
#endif

	/*
	 * Init applicative context and create the Cherry core context.
	 * Get CCC capabilities.
	 */
	aliro_access_manager_app_ctx.wait_sem = qsemaphore_init(0, 1);
	aliro_access_manager_app_ctx.core_error = false;
	aliro_access_manager_app_ctx.capabilities_event = NULL;

	QLOGI("Initializing Cherry ...");
	if (!init_cherry(&aliro_access_manager_app_ctx, params->device,
			 params->log_level, calib)) {
		ret = -EINVAL;
		goto error_init_cherry;
	}
	QLOGI("Cherry successfully initialized.");

	/*
	 * Create the aliro uwb adapter.
	 */
	if (!aliro_access_manager_app_ctx.capabilities_event) {
		QLOGE("CCC Capabilities not received.");
		goto error_init_adapter;
	}

	QLOGI("Initializing Aliro adapter ...");
	aliro_ctx = aliro_uwb_adapter_create_reader(
		aliro_access_manager_app_ctx.cherry_ctx,
		aliro_access_manager_app_ctx.capabilities_event->data
			.device_caps,
		&reader_config);
	if (!aliro_ctx) {
		ret = -EINVAL;
		goto error_init_adapter;
	}
	QLOGI("Aliro adapter successfully initialized.");

	aliro_uwb_adapter_set_diagnostics(aliro_ctx, diag_config);

	cherry_core_event_free(aliro_access_manager_app_ctx.capabilities_event);
	aliro_access_manager_app_ctx.capabilities_event = NULL;

	/*
	 * Create the aliro uwb session.
	 */
	QLOGI("Initializing Aliro session ...");
	session_ctx = aliro_uwb_session_create(
		aliro_ctx, params->session_id, &aliro_uwb_session_cb,
		&aliro_uwb_adapter_transmit_message, NULL);
	if (!session_ctx) {
		ret = -EINVAL;
		goto error_init_session;
	}
	QLOGI("Aliro session successfully initialized.");

	QLOGI("Set URSK ...");
	if (aliro_uwb_session_set_ursk(session_ctx, ursk) !=
	    ALIRO_UWB_ERR_NONE) {
		QLOGI("Fail set URSK.");
		goto error_set_ursk;
	}

#ifdef ALIRO_ACCESS_MANAGER_INITIATE_RANGING_FROM_READER
	QLOGI("Init setup Aliro session ...");
	if (aliro_uwb_session_init_setup(session_ctx) != ALIRO_UWB_ERR_NONE) {
		QLOGE("Fail init setup.");
		goto error_init_setup;
	}
#else
	QLOGI("Receiving initiate ranging session message ...");
	initiate_ranging_session_message = build_initiate_ranging_message();
	if (!initiate_ranging_session_message) {
		goto error_message;
	}

	if (aliro_uwb_session_message_handle(
		    session_ctx, initiate_ranging_session_message) !=
	    ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to handle send initiate ranging session message.");
		goto error_message;
	}
#endif

	m2_message = build_m2(
		params->uwb_config_id, params->pulse_shape_combo,
		params->channel == 5 ? 0x01 : 0x02,
		user_device_sync_code_index_bitmask,
		params->minimum_ran_multiplier,
		build_chaps_per_slot_bitmask(params->number_chaps_per_slot),
		user_device_hopping_config_bitmask);

	if (!m2_message) {
		goto error_message;
	}

	if (aliro_uwb_session_message_handle(session_ctx, m2_message) !=
	    ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to handle M2 message.");
		goto error_message;
	}

	m4_message = build_m4(params->sts_index, params->uwb_time_us,
			      params->hop_mode_key, params->sync_code_index);

	if (!m4_message) {
		goto error_message;
	}

	/* Receiving M4 starts the session. */
	if (aliro_uwb_session_message_handle(session_ctx, m4_message) !=
	    ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to handle M4 message.");
		goto error_message;
	}

	/* TODO: manage another way to quit the app. */
	qtime_msleep(SESSION_RUN_TIME_MS);

	/*
	 * Suspend the session from the Readers's initiative, this ends up
	 * sending a Session Suspend Request over BLE.
	 */
	QLOGI("Call to suspend session.");
	if (aliro_uwb_session_suspend(session_ctx) != ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to suspend.");
		goto error_message;
	}

	suspend_message = build_suspend_response_message(0);
	if (!suspend_message) {
		goto error_message;
	}

	/* Handling of Session Suspend Response will suspend the session. */
	if (aliro_uwb_session_message_handle(session_ctx, suspend_message) !=
	    ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to handle Suspend Response message.");
		goto error_message;
	}
	/* Wait before resuming. */
	QLOGI("Please restart Controller with sts index 0xFF00 in the next 5s.");
	qtime_msleep(5000);

	QLOGI("Call to resume session.");
	/*
	 * Resume the session from the Reader's initiative, this ends up sending
	 * a Session Resume Request over BLE.
	 */
	if (aliro_uwb_session_resume(session_ctx) != ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to resume.");
		goto error_message;
	}

	resume_message = build_resume_response_message(0xFF00, 0);
	if (!resume_message) {
		goto error_message;
	}

	/* Handling of Session Resume Response will resume the session. */
	if (aliro_uwb_session_message_handle(session_ctx, resume_message) !=
	    ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to handle Resume Response message.");
		goto error_message;
	}

	qtime_msleep(SESSION_RUN_TIME_MS);

	/*
	 * Suspend the session from the User Device's initiative.
	 */
	user_suspend_message =
		build_suspend_request_message(params->session_id);
	if (!user_suspend_message) {
		goto error_message;
	}

	/*
	 * Handling of Session Suspend Request will suspend the session and send
	 * a Session Suspend Response over BLE.
	 */
	if (aliro_uwb_session_message_handle(
		    session_ctx, user_suspend_message) != ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to handle Suspend Request message.");
		goto error_message;
	}
	/* Wait after sending suspend request. */
	qtime_msleep(SESSION_RUN_TIME_MS);

error_message:
	if (user_suspend_message)
		qfree(user_suspend_message);
	if (resume_message)
		qfree(resume_message);
	if (suspend_message)
		qfree(suspend_message);
	if (m4_message)
		qfree(m4_message);
	if (m2_message)
		qfree(m2_message);
	if (initiate_ranging_session_message)
		qfree(initiate_ranging_session_message);
#ifdef ALIRO_ACCESS_MANAGER_INITIATE_RANGING_FROM_READER
error_init_setup:
#endif
error_set_ursk:
	aliro_uwb_session_destroy(session_ctx);
error_init_session:
	aliro_uwb_adapter_destroy(aliro_ctx);
error_init_adapter:
	close_cherry(&aliro_access_manager_app_ctx);
error_init_cherry:
	qsemaphore_deinit(aliro_access_manager_app_ctx.wait_sem);
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	/* Destroy calib */
	if (params->config_path && calib) {
		cherry_calib_destroy((struct cherry_calib *)calib);
	}
error_calib:
#endif
	return ret;
}

#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
int main(int argc, char *argv[])
{
	return main_aliro_access_manager_app(argc, argv);
}
#endif

static struct app_aliro_access_manager_parameter
	DEFAULT_ALIRO_ACCESS_MANAGER_PARAMS = {
		.session_id = 1,
		.uwb_config_id = 0x0000,
		.pulse_shape_combo = 0x11,
		.channel = 5,
		.sync_code_index = 10,
		.minimum_ran_multiplier = 1,
		.number_chaps_per_slot = 6,
		.hopping_config = ALIRO_HOPPING_CONFIG_DISABLED,
		.hop_mode_key = { 0x4c, 0x57, 0x72, 0xbc },
		.sts_index = 0,
		.mac_mode = 0x00,
		.uwb_time_us = 0,
		.r1_antennas = { 0, 0 },
		.r2_antennas = { 0, 0 },
		.device = "/dev/uci0",
		.log_level = CHERRY_LOG_LEVEL_WARN,
		.calib_nb = 0,
#ifdef CONFIG_CHERRY_CALIB_FOLDER
		.country_code = NULL,
		.config_path = NULL,
#endif
	};

int main_aliro_access_manager_app(int argc, char *argv[])
{
	struct app_aliro_access_manager_parameter params =
		DEFAULT_ALIRO_ACCESS_MANAGER_PARAMS;

	if (!get_runtime_aliro_access_manager_app_param(argc, argv, &params))
		return -1;

	return do_aliro(&params);
}
