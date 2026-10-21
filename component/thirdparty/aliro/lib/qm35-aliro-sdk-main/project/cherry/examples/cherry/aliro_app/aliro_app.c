/*
 * This example purpose is to launch an Aliro session either as Initator or Responder
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "aliro_app.h"

#include "aliro_app_params.h"

#include <stdint.h>

#ifdef CONFIG_CHERRY_CALIB_FOLDER
#include <cherry/cherry_calib_folder.h>
#endif
#include <cherry/cherry_ccc.h>
#include <qmalloc.h>
#include <qsemaphore.h>
#include <util_calib_default.h>
#include <util_calib_qm35825.h>
#include <util_dump.h>
#include <util_dump_ccc.h>
#include <util_log.h>

/* Default URSK key definition */
#define DEFAULT_URSK_KEY                                                      \
	{                                                                     \
		0x30, 0x31, 0x30, 0x32, 0x30, 0x33, 0x30, 0x34, 0x30, 0x35,   \
			0x30, 0x36, 0x30, 0x37, 0x30, 0x38, 0x30, 0x39, 0x31, \
			0x30, 0x31, 0x31, 0x31, 0x32, 0x31, 0x33, 0x31, 0x34, \
			0x31, 0x35, 0x31, 0x36                                \
	}
#define DEFAULT_URSK_KEY_SIZE 32

/**
 * In this example we will create a cherry context and a Aliro session for an Aliro Initiator (default) or an Aliro Responder.
 * Then we will start the session and let it run 50 measurements (by default) before stopping it
 * and destroying the session and context we created.
 */
struct app_context {
	struct cherry *cherry_ctx;
	bool is_sip;
	bool is_package_id_known;
	uint32_t device_id;
	uint8_t device_soi;
	bool error;
	bool stop;
	bool deinit;
	uint16_t nb_measurements;
	struct qsemaphore *wait_sem;
	struct app_aliro_parameter *params;
	bool has_ant_set;
	bool has_lut_set;
	const struct cherry_calib *calib;
	struct qsemaphore *calib_check_sem;
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	struct cherry_calib *country_calib;
#endif
};

static void core_cb(struct cherry_core_event *event, void *user_data)
{
	struct app_context *app_ctx = user_data;

	util_dump_core_event(event);

	switch (event->type) {
	case CHERRY_CORE_EVENT_TYPE_DEVICE_INFO: {
		if (event->data.device_info->status_err == CHERRY_ERR_NONE) {
			app_ctx->device_id = event->data.device_info->device_id;
			if (event->data.device_info->package_id) {
				app_ctx->is_sip = true;
			}
			app_ctx->device_soi =
				event->data.device_info->soi_variant;
			app_ctx->is_package_id_known = true;
			qsemaphore_give(app_ctx->wait_sem);
		}
		break;
	}
	case CHERRY_CORE_EVENT_TYPE_ERROR:
		app_ctx->error = true;
		break;
	case CHERRY_CORE_EVENT_TYPE_GET_CALIB: {
		struct cherry_calib *calib = event->data.get_calib->calib;
		if (check_calib(calib, &app_ctx->has_ant_set,
				&app_ctx->has_lut_set))
			qsemaphore_give(app_ctx->calib_check_sem);
		break;
	}
	default:
		break;
	}
	/* Free allocated event. */
	cherry_core_event_free(event);
}

static void ccc_cb(struct cherry_ccc_event *event, void *user_data)
{
	struct app_context *app_ctx = user_data;

	util_dump_session_ccc(event, app_ctx->params->config->session_id);

	switch (event->type) {
	case CHERRY_CCC_EVENT_TYPE_SESSION_STATUS:
		switch (event->data.status->session_state) {
		case CHERRY_CCC_SESSION_STATE_DEINIT:
			app_ctx->deinit = true;
			break;
		case CHERRY_CCC_SESSION_STATE_IDLE:
			if (app_ctx->nb_measurements > 0)
				app_ctx->stop = true;
			break;
		default:
			break;
		}
		break;
	case CHERRY_CCC_EVENT_TYPE_SESSION_ERROR:
		app_ctx->error = true;
		break;
	case CHERRY_CCC_EVENT_TYPE_SESSION_CONTROLEE_REPORT:
	case CHERRY_CCC_EVENT_TYPE_SESSION_CONTROLLER_REPORT:
		app_ctx->nb_measurements++;
		if (app_ctx->nb_measurements ==
		    app_ctx->params->max_nb_measurements)
			app_ctx->stop = true;
		break;
	default:
		break;
	}

	/* Free allocated event. */
	cherry_ccc_event_free(event);
}

static void close_cherry(struct app_context *app_ctx)
{
	cherry_destroy_sync(app_ctx->cherry_ctx);

#ifdef CONFIG_CHERRY_CALIB_FOLDER
	if (app_ctx->params->config_path && app_ctx->country_calib) {
		cherry_calib_destroy(app_ctx->country_calib);
	}
#endif

	return;
}

static bool check_calib_loaded(struct app_context *app_ctx)
{
	enum cherry_err err;
	char **keys = qmalloc(util_calib_default.n_keys * sizeof(char *));
	if (!keys) {
		QLOGE("Unable to allocate memory for keys.");
		return false;
	}

	for (uint32_t index = 0; index < util_calib_default.n_keys; index++)
		keys[index] = (char *)util_calib_default.keys[index].name;
	err = cherry_get_calib(app_ctx->cherry_ctx, (const char **)keys,
			       util_calib_default.n_keys);
	if (err) {
		QLOGE("cherry_get_calib failed with error %d.", err);
		qfree(keys);
		return false;
	}
	if (qsemaphore_take(app_ctx->calib_check_sem, 1000)) {
		qfree(keys);
		return false;
	}
	qfree(keys);

	if ((app_ctx->device_id == DEVICE_ID_QM357 ||
	     (app_ctx->device_id == DEVICE_ID_QM358))) {
		/* Select proper configuration. */
		enum device_chip chip = get_device_chip(app_ctx->device_id,
							app_ctx->device_soi);
		if (chip != QM35825) {
			choose_calib(&app_ctx->calib, chip, app_ctx->is_sip);
		} else {
			if (!app_ctx->has_ant_set) {
				QLOGD("Apply full calibration ...");
				app_ctx->calib = &util_calib_qm35825;
			} else if (!app_ctx->has_lut_set) {
				QLOGD("Apply partial calibration ...");
				app_ctx->calib = &util_partial_calib_qm35825;
			}
		}
	}

	return true;
}

static bool init_cherry(struct app_context *app_ctx)
{
	enum cherry_err err;
	enum qerr qerr;

	app_ctx->cherry_ctx = NULL;
	app_ctx->is_sip = false;
	app_ctx->is_package_id_known = false;
	app_ctx->device_id = 0;
	app_ctx->has_ant_set = false;
	app_ctx->has_lut_set = false;
	app_ctx->calib = NULL;
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	app_ctx->country_calib = NULL;
#endif

	app_ctx->cherry_ctx =
		cherry_create(app_ctx->params->device, &core_cb, app_ctx);
	if (!app_ctx->cherry_ctx) {
		QLOGE("cherry_create failed !!!");
		return false;
	}

	cherry_set_log_level(app_ctx->cherry_ctx, app_ctx->params->log_level,
			     CHERRY_LOG_MODULE_ALL);

	if ((err = cherry_get_device_info(app_ctx->cherry_ctx)) !=
	    CHERRY_ERR_NONE) {
		QLOGD("cherry_get_device_info failed with error %d", err);
		goto err;
	}

	if ((err = cherry_get_device_stats(app_ctx->cherry_ctx)) !=
	    CHERRY_ERR_NONE) {
		QLOGD("cherry_get_device_stats failed with error %d", err);
		goto err;
	}

	/* Wait device info. */
	if ((qerr = qsemaphore_take(app_ctx->wait_sem, 3000))) {
		QLOGD("error in qsemaphore_take : %d", qerr);
		goto err;
	}

	if (!app_ctx->is_package_id_known) {
		QLOGD("error: package id is unknown");
		goto err;
	}

	if (!check_calib_loaded(app_ctx)) {
		QLOGD("error: calibration check failed");
		goto err;
	}

#ifdef CONFIG_CHERRY_CALIB_FOLDER
	if (app_ctx->params->config_path != NULL) {
		QLOGD("Apply calibration from config file %s",
		      app_ctx->params->config_path);
		app_ctx->country_calib =
			cherry_calib_folder_load(app_ctx->params->config_path,
						 app_ctx->params->country_code);
		if (!app_ctx->country_calib) {
			QLOGD("Error loading country code files");
			goto err;
		}
		if ((err = cherry_set_calib(app_ctx->cherry_ctx,
					    app_ctx->country_calib)) !=
		    CHERRY_ERR_NONE) {
			QLOGD("cherry_set_calib_keys failed with error %d",
			      err);
			goto err;
		}
	} else {
#endif
		if (app_ctx->calib) {
			/* Regular calibration without mac mode 1 */
			err = cherry_set_calib(app_ctx->cherry_ctx,
					       app_ctx->calib);
			if (err != CHERRY_ERR_NONE) {
				QLOGD("cherry_set_calib_keys failed with error %d",
				      err);
				goto err;
			}
		} else {
			QLOGD("Calibration already loaded.");
		}
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	}
#endif

	return true;
err:
	close_cherry(app_ctx);
	return false;
}

static bool do_ranging(struct app_context *app_ctx)
{
	struct cherry_ccc_session *session;
	enum cherry_err err;
	struct app_aliro_parameter *params = app_ctx->params;
	struct cherry_ccc_aliro_session_config *config = params->config;
	uint8_t ursk_key[DEFAULT_URSK_KEY_SIZE] = DEFAULT_URSK_KEY;

	app_ctx->stop = false;
	app_ctx->deinit = false;
	app_ctx->error = false;
	app_ctx->nb_measurements = 0;

	QLOGD("Ranging with %lu ms intervals between each sequence as %s.",
	      config->ranging_duration_ms,
	      params->is_controller ? "controller" : "controlee");

	if (params->is_controller) {
		session = cherry_ccc_session_create_aliro_initiator(
			app_ctx->cherry_ctx, ccc_cb, app_ctx, params->config,
			params->nb_controlee);
		if (!session) {
			QLOGE("cherry_ccc_session_create_aliro_initiator failed.");
		}
	} else {
		session = cherry_ccc_session_create_aliro_responder(
			app_ctx->cherry_ctx, ccc_cb, app_ctx, params->config);
		if (!session) {
			QLOGE("cherry_ccc_session_create_aliro_responder failed.");
		}
	}

	if (!session)
		return false;

	/* Default key. */
	err = cherry_ccc_session_set_ursk(session, ursk_key);
	if (err) {
		QLOGE("cherry_ccc_session_set_ursk failed with error %d.", err);
		goto err;
	}

	if (params->r1_antennas[0] || params->r1_antennas[1]) {
		err = cherry_ccc_session_set_antennas(session,
						      params->r1_antennas[0],
						      params->r1_antennas[1]);
		if (err) {
			QLOGE("cherry_ccc_session_set_antennas failed with error %d.",
			      err);
			goto err;
		}
	}

	if (params->r2_antennas[0] || params->r2_antennas[1]) {
		err = cherry_ccc_session_set_round2_antennas(
			session, params->r2_antennas[0],
			params->r2_antennas[1]);
		if (err) {
			QLOGE("cherry_ccc_session_set_round2_antennas failed with error %d.",
			      err);
			goto err;
		}
	}

	err = cherry_ccc_session_start(session);
	if (err) {
		QLOGE("cherry_ccc_session_start failed with error %d.", err);
		goto err;
	}

	/**
	 * The sessions will stop when the requested number of measurement has been reached.
	 * The client application is free to do anything else until the session gets stopped.
	 */
	while (!app_ctx->stop && !app_ctx->error)
		qsemaphore_take(app_ctx->wait_sem, 100);
	if (app_ctx->stop) {
		err = cherry_ccc_session_stop(session);
		if (err) {
			QLOGE("cherry_ccc_session_stop failed with error %d.",
			      err);
			goto err;
		}
	}

err:
	cherry_ccc_session_destroy(session);

	while (!app_ctx->deinit && !app_ctx->error)
		qsemaphore_take(app_ctx->wait_sem, 100);

	return (err == CHERRY_ERR_NONE) ? true : false;
}

static int do_ccc(struct app_aliro_parameter *params)
{
	struct app_context app_ctx;
	bool ret;

	app_ctx.params = params;

	app_ctx.wait_sem = qsemaphore_init(0, 1);
	app_ctx.calib_check_sem = qsemaphore_init(0, 1);

	if (!init_cherry(&app_ctx)) {
		qsemaphore_deinit(app_ctx.wait_sem);
		qsemaphore_deinit(app_ctx.calib_check_sem);
		return -1;
	}

	ret = do_ranging(&app_ctx);

	close_cherry(&app_ctx);

	qsemaphore_deinit(app_ctx.wait_sem);
	qsemaphore_deinit(app_ctx.calib_check_sem);

	return (ret ? 0 : -1);
}

#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
int main(int argc, char *argv[])
{
	return main_aliro_app(argc, argv);
}
#endif

static struct cherry_ccc_aliro_session_config default_config = {
	.session_id = 1,
	.uwb_config_id = 0x0000,
	.pulse_shape_combo = 0x11,
	.channel = 5,
	.sync_code_index = 10,
	.ranging_duration_ms = 96,
	.slot_per_rr = 12,
	.slot_duration = 2400,
	.hopping_mode = CHERRY_CCC_HOPPING_MODE_DISABLE,
	.hop_mode_key = { 0x4c, 0x57, 0x72, 0xbc },
	.sts_index = 0,
	.mac_mode = 0x00,
	.uwb_time_us = 0
};

static struct app_aliro_parameter DEFAULT_ALIRO_PARAMS = {
	.is_controller = true,
	.config = &default_config,
	.nb_controlee = 1,
	.r1_antennas = { 0, 0 },
	.r2_antennas = { 0, 0 },
	.max_nb_measurements = -1,
	.device = "/dev/uci0",
	.log_level = CHERRY_LOG_LEVEL_WARN,
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	.country_code = NULL,
	.config_path = NULL,
#endif
};

int main_aliro_app(int argc, char *argv[])
{
	struct app_aliro_parameter params = DEFAULT_ALIRO_PARAMS;

	if (!get_runtime_aliro_app_param(argc, argv, &params))
		return -1;

	return do_ccc(&params);
}
