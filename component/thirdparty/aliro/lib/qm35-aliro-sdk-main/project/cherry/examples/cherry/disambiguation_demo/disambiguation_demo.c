/*
 * This example purpose is to launch a radar session.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "disambiguation_demo.h"

#include "disambiguation_demo_params.h"
#include "util_calib_disambiguation.h"

#include <aliro_disambiguation.h>
#include <cherry/cherry_ccc.h>
#include <cherry/cherry_radar.h>
#include <qerr.h>
#include <qmalloc.h>
#include <qsemaphore.h>
#include <util_calib_default.h>
#include <util_common_param.h>
#include <util_dump.h>
#include <util_dump_ccc.h>
#include <util_log.h>

#ifdef CONFIG_CHERRY_EXAMPLES_ZEPHYR
#include <zephyr/drivers/gpio.h>
#include <zephyr/timing/timing.h>
#endif

/**
 * In this example we will create a cherry context and a radar session.
 * Then we will start the session and let it run.
 */
#ifdef CONFIG_CHERRY_EXAMPLES_ZEPHYR
static const struct gpio_dt_spec door_led =
	GPIO_DT_SPEC_GET(DT_ALIAS(door_led), gpios);
static const struct gpio_dt_spec front_led =
	GPIO_DT_SPEC_GET(DT_ALIAS(front_led), gpios);
#endif

static struct radar_parameter DEFAULT_RADAR_PARAM = {
	.burst_period_ms = 48,
	.sweep_period_rstu = 1200,
	.sweeps_per_burst = 1,
	.samples_per_sweep = ALIRO_DISAMBIGUATION_SAMPLES_PER_SWEEP,
	.number_of_bursts = 0,
	.sweep_offset = -3,
	.tx_profile_idx = 0,
	.preamble_duration = CHERRY_COMMON_PREAMBLE_DURATION_32,
	.rframe_config = CHERRY_COMMON_RFRAME_CONFIG_SP1,
	.preamble_code_index = 25,
	.ant_set_id = RADAR_ANT_23_SET_ID,
#ifdef CONFIG_Q_MTI_ALGORITHM
	.enable_mti = false,
#endif
	.channel = 9,
	.session_id = 2
};

static struct cherry_ccc_aliro_session_config DEFAULT_ALIRO_CONFIG = {
	.session_id = 0x12345678,
	.uwb_config_id = 0x0000,
	.pulse_shape_combo = 0x11,
	.channel = 9,
	.sync_code_index = 9,
	.ranging_duration_ms = 96,
	.slot_per_rr = 6,
	.slot_duration = 1200,
	.hopping_mode = CHERRY_CCC_HOPPING_MODE_CONTINUOUS_DEFAULT,
	.hop_mode_key = { 0x4c, 0x57, 0x72, 0xbc },
	.sts_index = 0,
	.mac_mode = 0x00,
	.uwb_time_us = 0
};

static struct aliro_parameter DEFAULT_ALIRO_PARAM = {
	.config = { NULL },
	.nb_aliro_session = 2,
	.r1_antennas = { 0, 0 },
	.r2_antennas = { 0, 0 },
	.ant_set_id = TWR_ANT_23_SET_ID
};

static struct app_parameter DEFAULT_PARAM = { .radar_cfg = &DEFAULT_RADAR_PARAM,
					      .aliro_cfg = &DEFAULT_ALIRO_PARAM,
					      .file = NULL,
					      .device = "/dev/uci0",
					      .log_level =
						      CHERRY_LOG_LEVEL_WARN,
#ifdef CONFIG_CHERRY_CALIB_FOLDER
					      .country_code = NULL,
					      .config_path = NULL,
#endif

					      .distance_offset = 0, // in cm
					      .pdoa_offset_q4_11 = 0,
					      .disambiguation_params = {
						      .max_cir_threshold = 450,
						      .p_ratio_threshold = 0.6f,
						      .nb_blocks_threshold = 10,
						      .radar_distance = 0,
						      .noise_threshold = 15,
						      .shadow_noise_threshold =
							      8,
						      .blind_distance = 30,
						      .secure_bubble_radius =
							      80,
					      } };

const char *radar_state_to_str(enum cherry_radar_session_state);
const char *radar_reason_to_str(enum cherry_radar_state_change_reason);
const char *ccc_state_to_str(enum cherry_ccc_session_state);
const char *ccc_reason_to_str(enum cherry_ccc_state_change_reason);

struct radar_session_context {
	struct cherry_radar_session *session;
	uint32_t session_id;
	bool error;
	bool stop;
	bool deinit;
	bool first_frame;
	uint32_t nb_cir;
#ifdef DOORLOCK_DUMP_CIR
	char *samples_buffer;
#endif
	struct app_parameter *params;
};

struct aliro_session_context {
	struct cherry_ccc_session *session;
	uint32_t session_id;
	uint8_t session_idx;
	uint16_t nb_measurements;
	bool error;
	bool stop;
	bool deinit;
	uint32_t nb_ranging;
	uint32_t nb_pdoa;
	struct app_parameter *params;
};

struct app_context {
	struct cherry *cherry_ctx;
	bool is_sip;
	bool is_package_id_known;
	uint32_t device_id;
	uint8_t device_soi;
	bool core_error;
	struct qsemaphore *wait_sem;
	struct app_parameter *params;
	struct aliro_session_context
		aliro_session_ctx[ALIRO_DISAMBIGUATION_NB_SESSION_MAX];
	struct radar_session_context radar_session_ctx;
	bool has_ant_set;
	bool has_lut_set;
	const struct cherry_calib *calib;
	struct qsemaphore *calib_check_sem;
};

const uint16_t controlee_address[] = { CONTROLEE_1_MAC_ADDRESS };

static void core_cb(struct cherry_core_event *event, void *user_data)
{
	struct app_context *app_ctx = user_data;

	util_dump_core_event(event);

	switch (event->type) {
	case CHERRY_CORE_EVENT_TYPE_DEVICE_STATUS:
		if (event->data.device_status->state ==
		    CHERRY_CORE_DEVICE_STATE_ERROR) {
			app_ctx->core_error = true;
		}
		break;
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
		app_ctx->core_error = true;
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
	return;
}

static void radar_cb(struct cherry_radar_event *event, void *user_data)
{
	struct radar_session_context *radar_context = user_data;

#ifdef DOORLOCK_DUMP_CIR
	util_dump_session_radar(event, params->file,
				radar_context->samples_buffer,
				radar_context->first_frame);
#endif

	switch (event->type) {
	case CHERRY_RADAR_EVENT_TYPE_SESSION_STATUS:
		QLOGI("RADAR status changed: %s",
		      radar_state_to_str(event->data.status->session_state));
		QLOGI("Change reason: %s",
		      radar_reason_to_str(event->data.status->reason_code));
		switch (event->data.status->session_state) {
		case CHERRY_RADAR_SESSION_STATE_DEINIT:
			radar_context->deinit = true;
			break;
		case CHERRY_RADAR_SESSION_STATE_IDLE:
			if (event->data.status->reason_code ==
			    CHERRY_RADAR_STATE_CHANGE_REASON_MAX_MEASUREMENT)
				radar_context->stop = true;
			break;
		default:
			break;
		}
		break;
	case CHERRY_RADAR_EVENT_TYPE_SESSION_ERROR:
		radar_context->error = true;
		QLOGE("Error RADAR event: %s",
		      cherry_err_str(event->data.error->status_err));
		break;
	case CHERRY_RADAR_EVENT_TYPE_SESSION_REPORT:
		struct cherry_radar_session_report *r = event->data.report;
		radar_context->first_frame = false;
		aliro_disambiguation_put_cir_buffer(
			r->sweeps[0].data_fragments[0].data,
			r->sweeps[0].data_fragments[0].size);
		radar_context->nb_cir++;
		break;
	default:
		break;
	}

	/* Free allocated event. */
	cherry_radar_event_free(event);
}

static void aliro_cb(struct cherry_ccc_event *event, void *user_data)
{
	struct aliro_session_context *session_ctx = user_data;
	struct app_parameter *params = session_ctx->params;

	/* Uncomment the line below to display the CCC notification data. */
	/* util_dump_session_ccc(event, session_ctx->session_id); */

	switch (event->type) {
	case CHERRY_CCC_EVENT_TYPE_SESSION_STATUS:
		QLOGI("ALIRO status changed: %s",
		      ccc_state_to_str(event->data.status->session_state));
		QLOGI("Change reason: %s",
		      ccc_reason_to_str(event->data.status->reason_code));
		switch (event->data.status->session_state) {
		case CHERRY_CCC_SESSION_STATE_DEINIT:
			session_ctx->deinit = true;
			break;
		case CHERRY_CCC_SESSION_STATE_IDLE:
			break;
		default:
			break;
		}
		break;
	case CHERRY_CCC_EVENT_TYPE_SESSION_ERROR:
		session_ctx->error = true;
		break;
	case CHERRY_CCC_EVENT_TYPE_SESSION_CONTROLEE_REPORT:
		const struct cherry_ccc_controlee_session_report *results =
			event->data.controlee_report;
		session_ctx->nb_measurements++;
		if (results->n_measurements != 1 ||
		    results->measurements[0].frame_status !=
			    CHERRY_COMMON_FRAME_STATUS_OK) {
			/* Status not OK, handle the error, put a dummy data to avoid desynchro with radar. */
			aliro_disambiguation_put_distance_data(
				0, session_ctx->session_idx, true, 1);
		}
		if (!results->measurements[0].frame_status) {
			/* Status OK, handle the data. */
			aliro_disambiguation_put_distance_data(
				results->measurements[0].distance_cm -
					params->distance_offset,
				session_ctx->session_idx, false, 1);
		}
		session_ctx->nb_ranging++;
		break;
	case CHERRY_CCC_EVENT_TYPE_SESSION_DIAGNOSTIC_REPORT:
		const struct cherry_common_diag_report *diag_report =
			event->data.diagnostics;
		int16_t pdoa = 0;
		bool pdoa_err = false;
		float rssi = 0;
		bool rssi_err = false;

		if (diag_report->n_frame_report != 5) {
			aliro_disambiguation_put_pdoa_rssi_data(
				0, 0, session_ctx->session_idx, true, true, 1);
			session_ctx->nb_pdoa++;
			goto end;
		}
		if (diag_report->frame_report[1].n_aoa) {
			/* Handle AOA data. */
			pdoa = diag_report->frame_report[1].aoas[0].pdoa -
			       params->pdoa_offset_q4_11;
		} else {
			pdoa_err = true;
		}
		if (diag_report->frame_report[1].n_seg_metrics) {
			rssi = diag_report->frame_report[1]
				       .seg_metrics[0]
				       .rsl_q8;
		} else {
			rssi_err = true;
		}
		aliro_disambiguation_put_pdoa_rssi_data(
			pdoa, rssi, session_ctx->session_idx, pdoa_err,
			rssi_err, 1);
		session_ctx->nb_pdoa++;
		break;
	default:
		break;
	}

end:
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

	if (!app_ctx->has_ant_set) {
		QLOGD("Apply full calibration ...");
		app_ctx->calib = &doorlock_calib;
	} else if (!app_ctx->has_lut_set) {
		QLOGD("Apply partial calibration ...");
		app_ctx->calib = &doorlock_calib;
	}
	return true;
}

static bool init_cherry(struct app_context *app_ctx)
{
	enum cherry_err err;
	enum qerr qerr;

	app_ctx->cherry_ctx = NULL;
	app_ctx->is_package_id_known = false;
	app_ctx->device_id = 0;
	app_ctx->has_ant_set = false;
	app_ctx->has_lut_set = false;
	app_ctx->calib = NULL;
	app_ctx->is_sip = false;
	app_ctx->core_error = false;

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
	if (app_ctx->calib) {
		err = cherry_set_calib(app_ctx->cherry_ctx, app_ctx->calib);
		if (err != CHERRY_ERR_NONE) {
			QLOGD("cherry_set_calib_keys failed with error %d",
			      err);
			goto err;
		}
	} else {
		QLOGD("Calibration already loaded.");
	}

	return true;
err:
	close_cherry(app_ctx);
	return false;
}

bool prepare_and_start_radar_session(struct app_context *app_ctx)
{
	struct cherry_radar_session *session;
	enum cherry_err err;
	struct radar_parameter *radar_cfg = app_ctx->params->radar_cfg;

	session = cherry_radar_session_create(
		app_ctx->cherry_ctx, radar_cb, &app_ctx->radar_session_ctx,
		radar_cfg->session_id, radar_cfg->burst_period_ms,
		radar_cfg->sweep_period_rstu, radar_cfg->sweeps_per_burst,
		radar_cfg->samples_per_sweep, radar_cfg->ant_set_id);
	if (!session) {
		QLOGE("cherry_radar_session_create failed.");
		return false;
	}

	app_ctx->radar_session_ctx.session = session;
	app_ctx->radar_session_ctx.session_id = radar_cfg->session_id;
	app_ctx->radar_session_ctx.deinit = false;
	app_ctx->radar_session_ctx.error = false;
	app_ctx->radar_session_ctx.stop = false;

	err = cherry_radar_session_set_rframe_config(session,
						     radar_cfg->rframe_config);
	if (err) {
		QLOGE("cherry_radar_session_set_rframe_config failed with error %d.",
		      err);
		return false;
	}

	err = cherry_radar_session_set_preamble_code_index(
		session, radar_cfg->preamble_code_index);
	if (err) {
		QLOGE("cherry_radar_session_set_preamble_code_index failed with error %d.",
		      err);
		return false;
	}

	err = cherry_radar_session_set_preamble_duration(
		session, radar_cfg->preamble_duration);
	if (err) {
		QLOGE("cherry_radar_session_set_preamble_duration failed with error %d.",
		      err);
		return false;
	}

	err = cherry_radar_session_set_number_of_bursts(
		session, radar_cfg->number_of_bursts);
	if (err) {
		QLOGE("cherry_radar_session_set_number_of_bursts failed with error %d.",
		      err);
		return false;
	}

	err = cherry_radar_session_set_sweep_offset(session,
						    radar_cfg->sweep_offset);
	if (err) {
		QLOGE("cherry_radar_session_set_sweep_offset failed with error %d.",
		      err);
		return false;
	}

	err = cherry_radar_session_set_tx_profile_idx(
		session, radar_cfg->tx_profile_idx);
	if (err) {
		QLOGE("cherry_radar_session_set_tx_profile_idx failed with error %d.",
		      err);
		return false;
	}

	err = cherry_radar_session_set_channel(session, radar_cfg->channel);
	if (err) {
		QLOGE("cherry_radar_session_set_channel failed with error %d.",
		      err);
		return false;
	}

	err = cherry_radar_session_start(session);
	if (err) {
		QLOGE("cherry_radar_session_start failed with error %d.", err);
		return false;
	}

	return true;
}

bool prepare_and_start_aliro_session(struct app_context *app_ctx)
{
	struct cherry_ccc_session *session;
	enum cherry_err err;
	struct aliro_parameter *aliro_cfg = app_ctx->params->aliro_cfg;
	struct cherry_ccc_aliro_session_config *session_cfg;
	uint8_t session_idx = 0;
	uint8_t ursk_key[DEFAULT_URSK_KEY_SIZE] = DEFAULT_URSK_KEY;

	if (!aliro_cfg) {
		QLOGE("aliro_cfg is null.");
		return false;
	}

	for (session_idx = 0; session_idx < aliro_cfg->nb_aliro_session;
	     session_idx++) {
		session_cfg = (struct cherry_ccc_aliro_session_config *)qmalloc(
			sizeof(struct cherry_ccc_aliro_session_config));
		if (!session_cfg) {
			QLOGE("Aliro session config allocation failed");
			return false;
		}

		/* Initialisation of the Aliro session parameters. */
		memcpy(session_cfg, &DEFAULT_ALIRO_CONFIG,
		       sizeof(struct cherry_ccc_aliro_session_config));
		session_cfg->session_id += session_idx;
		aliro_cfg->config[session_idx] = session_cfg;

		session = cherry_ccc_session_create_aliro_responder(
			app_ctx->cherry_ctx, aliro_cb,
			&app_ctx->aliro_session_ctx[session_idx], session_cfg);
		if (!session) {
			QLOGE("cherry_ccc_session_create_aliro_responder failed.");
			return false;
		}

		app_ctx->aliro_session_ctx[session_idx].session = session;
		app_ctx->aliro_session_ctx[session_idx].session_id =
			session_cfg->session_id;
		app_ctx->aliro_session_ctx[session_idx].session_idx =
			session_idx;
		app_ctx->aliro_session_ctx[session_idx].nb_measurements = 0;
		app_ctx->aliro_session_ctx[session_idx].stop = false;
		app_ctx->aliro_session_ctx[session_idx].deinit = false;
		app_ctx->aliro_session_ctx[session_idx].error = false;
		app_ctx->aliro_session_ctx[session_idx].params =
			app_ctx->params;

		struct cherry_common_diag_cfg diag_config = {
			.aoa = true,
			.rssi = true,
		};
		err = cherry_ccc_session_set_diagnostics(session, diag_config);
		if (err) {
			QLOGE("cherry_ccc_session_set_diagnostics failed with error %d.",
			      err);
			return false;
		}

		/* Default key. */
		err = cherry_ccc_session_set_ursk(session, ursk_key);
		if (err) {
			QLOGE("cherry_ccc_session_set_ursk failed with error %d.",
			      err);
			return false;
		}

		if (aliro_cfg->r1_antennas[0] || aliro_cfg->r1_antennas[1]) {
			err = cherry_ccc_session_set_antennas(
				session, aliro_cfg->r1_antennas[0],
				aliro_cfg->r1_antennas[1]);
			if (err) {
				QLOGE("cherry_ccc_session_set_antennas failed with error %d.",
				      err);
				return false;
			}
		}

		if (aliro_cfg->r2_antennas[0] || aliro_cfg->r2_antennas[1]) {
			err = cherry_ccc_session_set_round2_antennas(
				session, aliro_cfg->r2_antennas[0],
				aliro_cfg->r2_antennas[1]);
			if (err) {
				QLOGE("cherry_ccc_session_set_round2_antennas failed with error %d.",
				      err);
				return false;
			}
		}

		/* The Aliro session shall be started first. */
		err = cherry_ccc_session_start(session);
		if (err) {
			QLOGE("cherry_aliro_session_start failed with error %d.",
			      err);
			return false;
		}
	}

	return true;
}

static int do_demo(struct app_parameter *params)
{
	struct app_context app_ctx;
	struct aliro_session_context *aliro_sess_ctx = NULL;
	uint16_t distance_min = 255;
	uint16_t distance_tmp;
	uint8_t amount_of_disamb = 0;
	struct disambiguation_debug_results results;
	bool all_deinit;
	bool error = false;

#ifdef CONFIG_TIMING_FUNCTIONS
	timing_t start_time, end_time;
	uint64_t total_cycles;
	uint64_t total_ns;
#endif

	app_ctx.params = params;
	app_ctx.wait_sem = qsemaphore_init(0, 1);
	app_ctx.calib_check_sem = qsemaphore_init(0, 1);

#ifdef DOORLOCK_DUMP_CIR
	app_ctx.samples_buffer =
		qmalloc(MAX_SAMPLES_PER_CIR * MAX_SAMPLE_LEN + 4 + 1);
	if (!app_ctx.samples_buffer) {
		QLOGE("failed to allocate samples buffer");
		return QERR_ENOMEM;
	}
#endif

#ifdef CONFIG_TIMING_FUNCTIONS
	timing_init();
	timing_start();
#endif

	aliro_disambiguation_init_processing();

	if (!init_cherry(&app_ctx)) {
		qsemaphore_deinit(app_ctx.wait_sem);
		qsemaphore_deinit(app_ctx.calib_check_sem);
		return -1;
	}

	if (!prepare_and_start_aliro_session(&app_ctx)) {
		goto err;
	}

	if (!prepare_and_start_radar_session(&app_ctx)) {
		goto err;
	}

	while (true) {
		distance_min = 65535;
		aliro_sess_ctx = NULL;
		for (uint8_t i = 0;
		     i < app_ctx.params->aliro_cfg->nb_aliro_session; i++) {
			/* First wait for buffers to be filled with at least ALIRO_DISAMBIGUATION_WINDOW_SIZE data. */
			if (app_ctx.radar_session_ctx.nb_cir <
				    ALIRO_DISAMBIGUATION_WINDOW_SIZE ||
			    app_ctx.aliro_session_ctx[i].nb_ranging <
				    ALIRO_DISAMBIGUATION_WINDOW_SIZE ||
			    app_ctx.aliro_session_ctx[i].nb_pdoa <
				    ALIRO_DISAMBIGUATION_WINDOW_SIZE)
				/* There are no data enough. */
				continue;

			distance_tmp =
				aliro_disambiguation_get_last_distance_data(i);
			if (distance_tmp > 0 && distance_tmp < distance_min) {
				distance_min = distance_tmp;
				aliro_sess_ctx = &app_ctx.aliro_session_ctx[i];
			}
		}

		if (aliro_sess_ctx) {
			/* There are data enough for processing. */
#ifdef CONFIG_TIMING_FUNCTIONS
			start_time = timing_counter_get();
#endif
			int door_open = aliro_disambiguation(
				aliro_sess_ctx->session_idx,
				&(app_ctx.params->disambiguation_params),
				&results);
#ifdef CONFIG_TIMING_FUNCTIONS
			end_time = timing_counter_get();
#endif
			/* Display some data every ~200ms */
			if (amount_of_disamb % 2 == 0) {
				QLOGE("open: %d, side: %d, distance: %d cm, pdoa: %f, session_id: %2x, p_ratio: %f, CIR: %d, blocks: %d",
				      door_open, results.side,
				      results.distance_cm, results.mean_pdoa,
				      aliro_sess_ctx->session_id,
				      results.p_ratio, results.CIR,
				      results.noise_blocks);
			}

#ifdef CONFIG_TIMING_FUNCTIONS
			total_cycles =
				timing_cycles_get(&start_time, &end_time);
			total_ns = timing_cycles_to_ns(total_cycles);
			//QLOGD("Processing took %u ms", (uint32_t)(total_ns/1000000));
#endif
#ifdef CONFIG_CHERRY_EXAMPLES_ZEPHYR
			if (door_open) {
				gpio_pin_set_dt(&door_led, 1);
			} else {
				gpio_pin_set_dt(&door_led, 0);
			}
			if (results.side) {
				gpio_pin_set_dt(&front_led, 1);
			} else {
				gpio_pin_set_dt(&front_led, 0);
			}
#endif
			amount_of_disamb++;

			qsemaphore_take(app_ctx.wait_sem, 100);
		} else {
			qsemaphore_take(app_ctx.wait_sem, 60);
		}
	}

err:
	if (app_ctx.radar_session_ctx.session) {
		cherry_radar_session_destroy(app_ctx.radar_session_ctx.session);
		while (!app_ctx.radar_session_ctx.deinit &&
		       !app_ctx.radar_session_ctx.error && !app_ctx.core_error)
			qsemaphore_take(app_ctx.wait_sem, 100);
	}
	for (uint8_t i = 0; i < params->aliro_cfg->nb_aliro_session; i++) {
		if (app_ctx.aliro_session_ctx[i].session) {
			cherry_ccc_session_destroy(
				app_ctx.aliro_session_ctx[i].session);
		} else {
			break;
		}
	}

	error = false;
	do {
		qsemaphore_take(app_ctx.wait_sem, 100);
		all_deinit = true;

		for (uint8_t i = 0; i < params->aliro_cfg->nb_aliro_session;
		     i++) {
			if (!app_ctx.aliro_session_ctx[i].session) {
				break;
			}

			if (!app_ctx.aliro_session_ctx[i].deinit) {
				all_deinit = false;
			}

			if (app_ctx.aliro_session_ctx[i].error) {
				error = true;
				break;
			}
		}
	} while (!all_deinit && !error && !app_ctx.radar_session_ctx.error);

	cherry_destroy_sync(app_ctx.cherry_ctx);
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	if (app_ctx.params->config_path != NULL) {
		cherry_calib_destroy(app_ctx.country_calib);
	}
#endif

	for (uint8_t i = 0; i < params->aliro_cfg->nb_aliro_session; i++) {
		if (params->aliro_cfg->config[i]) {
			qfree(params->aliro_cfg->config[i]);
			params->aliro_cfg->config[i] = NULL;
		}
	}

#ifdef DOORLOCK_DUMP_CIR
	qfree(app_ctx.samples_buffer);
#endif
	aliro_disambiguation_deinit_processing();
	qsemaphore_deinit(app_ctx.wait_sem);
	qsemaphore_deinit(app_ctx.calib_check_sem);

	return -1;
}

#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
int main(int argc, char *argv[])
{
	return main_disambiguation_demo(argc, argv);
}
#endif

int main_disambiguation_demo(int argc, char *argv[])
{
	struct app_parameter params = DEFAULT_PARAM;

#ifdef CONFIG_CHERRY_EXAMPLES_ZEPHYR
	int ret;

	if (!gpio_is_ready_dt(&door_led)) {
		QLOGE("The door led gpio is not ready");
		return -EIO;
	}
	ret = gpio_pin_configure_dt(&door_led, GPIO_OUTPUT_INACTIVE);
	if (ret != 0) {
		QLOGE("Error in the door led gpio configuration, %d", ret);
		return ret;
	}
	if (!gpio_is_ready_dt(&front_led)) {
		QLOGE("The front led gpio is not ready");
		return -EIO;
	}
	ret = gpio_pin_configure_dt(&front_led, GPIO_OUTPUT_INACTIVE);
	if (ret != 0) {
		QLOGE("Error in the front led gpio configuration, %d", ret);
		return ret;
	}
#endif

	if (!get_runtime_disambiguation_demo_param(argc, argv, &params))
		return -1;

	return do_demo(&params);
}
