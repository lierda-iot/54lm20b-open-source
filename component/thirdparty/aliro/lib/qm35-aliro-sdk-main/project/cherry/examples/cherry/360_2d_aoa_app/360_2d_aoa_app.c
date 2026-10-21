/*
 * This example demonstrates 360-degree 2D Angle of Arrival (AoA) capability
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "360_2d_aoa_app.h"

#include "360_2d_aoa_app_params.h"

#include <aoa_algorithm.h>
#include <npz_converter.h>
#include <stdint.h>
#include <string.h> /* For memset */

#ifdef CONFIG_CHERRY_CALIB_FOLDER
#include <cherry/cherry_calib_folder.h>
#endif
#include <cherry/cherry_fira.h>
#include <math.h>
#include <qmalloc.h>
#include <qsemaphore.h>
#include <util_calib_360_aoa.h>
#include <util_calib_default.h>
#include <util_convert.h>
#include <util_dump.h>
#include <util_dump_fira.h>
#include <util_log.h>
#include <util_torus_lut_ch5.h>
#include <util_torus_lut_ch9.h>

#define DEFAULT_RF_CHANNEL 9 /* Default RF channel as integer */
#define AOA_360_ANT_SET_ID 1 /* Ant set ID for 360-degree AoA configuration */
#define SESSION_ID 1 /* Default session ID */
/**
 * This example demonstrates the 360-degree 2D Angle of Arrival (AoA) feature.
 * It creates a cherry context and a FiRa session configured for 360-degree AoA measurements.
 * The app runs for a specified number of measurements before stopping and
 * cleaning up the session and context.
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
	struct app_360_2d_aoa_parameter *params;
	bool has_ant_set;
	bool has_lut_set;
	const struct cherry_calib *calib;
	struct qsemaphore *calib_check_sem;
	PDOAtoAOAConverter *converter;
#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
	LookupTable *npz_lut; /* For storing LUT from NPZ file */
	double **npz_array; /* For storing raw NPZ data */
	int npz_rows; /* Number of rows in NPZ data */
#endif
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	struct cherry_calib *country_calib;
#endif
};

static void compute_aoa(const struct cherry_common_diag_frame *frame,
			PDOAtoAOAConverter *converter, uint32_t frame_nuber)
{
	int aoa_value;
	PDOAs current_pdoa = { 0.0, 0.0, 0.0 };

	if (frame->aoas && frame->n_aoa > 0) {
		if (frame->n_aoa != 3) {
			QLOGE("Unexpected number of AoA measurements: %d",
			      frame->n_aoa);
			return;
		}
		/* Initialize structure with safe values */
		current_pdoa.pdoa1 =
			util_convert_pdoa_q4_11_to_deg(frame->aoas[0].pdoa);
		current_pdoa.pdoa2 =
			util_convert_pdoa_q4_11_to_deg(frame->aoas[1].pdoa);
		current_pdoa.pdoa3 =
			util_convert_pdoa_q4_11_to_deg(frame->aoas[2].pdoa);
		/* Get AoA value with error checking */
		aoa_value = get_aoa(converter, &current_pdoa);
		QLOGD("Frame %i processed AoA value: %d degrees.", frame_nuber,
		      aoa_value);
	}
}

static void compute_aoas(const struct cherry_common_diag_report *diag_report,
			 PDOAtoAOAConverter *converter)
{
	/* Access and process AoA measurements from diagnostics */
	for (uint32_t i = 0; i < diag_report->n_frame_report; i++) {
		const struct cherry_common_diag_frame *frame =
			&diag_report->frame_report[i];

		/* Validate frame data */
		if (!frame) {
			QLOGE("Null frame data at index %d", i);
			continue;
		}
		compute_aoa(frame, converter, i);
	}
}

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
		struct cherry_core_event_get_calib *get_calib =
			event->data.get_calib;
		enum cherry_err err = get_calib->status_err;

		if (err == CHERRY_ERR_NONE) {
			/* Mark calibration as successfully loaded */
			app_ctx->has_ant_set = true;
			app_ctx->has_lut_set = true;
		}
		qsemaphore_give(app_ctx->calib_check_sem);
		break;
	}
	default:
		break;
	}

	/* Free allocated event. */
	cherry_core_event_free(event);
}

static void fira_cb(struct cherry_fira_event *event, void *user_data)
{
	struct app_context *app_ctx = user_data;

	/* Validate input parameters to prevent null pointer dereferences */
	if (!event || !app_ctx || !app_ctx->params) {
		QLOGE("Invalid parameters in fira_cb");
		return;
	}

	util_dump_session_fira(event, SESSION_ID);

	switch (event->type) {
	case CHERRY_FIRA_EVENT_TYPE_SESSION_STATUS:
		if (!event->data.status) {
			QLOGE("Null status data in SESSION_STATUS event");
			break;
		}
		switch (event->data.status->session_state) {
		case CHERRY_FIRA_SESSION_STATE_DEINIT:
			app_ctx->deinit = true;
			break;
		case CHERRY_FIRA_SESSION_STATE_IDLE:
			if (app_ctx->nb_measurements > 0)
				app_ctx->stop = true;
			break;
		default:
			break;
		}
		break;
	case CHERRY_FIRA_EVENT_TYPE_SESSION_ERROR:
		app_ctx->error = true;
		break;
	case CHERRY_FIRA_EVENT_TYPE_SESSION_TWR_RANGING_REPORT:
		app_ctx->nb_measurements++;
		break;
	case CHERRY_FIRA_EVENT_TYPE_SESSION_DIAGNOSTIC_REPORT: {
		struct cherry_common_diag_report *diag;
		/* Validate diagnostic data exists */
		if (!event->data.diagnostics) {
			QLOGE("Null diagnostics data in SESSION_DIAGNOSTIC_REPORT event");
			break;
		}
		diag = event->data.diagnostics;

		if (diag->n_frame_report > 0) {
			/* Ensure converter is initialized */
			if (!app_ctx->converter) {
				QLOGE("PDOAtoAOAConverter not initialized");
				break;
			}
			compute_aoas(diag, app_ctx->converter);
		}
		break;
	}
	default:
		break;
	}

	/* Free allocated event. */
	if (event) {
		cherry_fira_event_free(event);
	}
}

static void close_cherry(struct app_context *app_ctx)
{
	if (!app_ctx) {
		return;
	}

	/* Clean up converter and filter if they're still allocated */
	if (app_ctx->converter) {
		/* Check if we still have a filter - it might have been freed in do_360_2d_aoa */
		MovingAverageFilter *filter = app_ctx->converter->filter;

		/*
		 * Don't free the LUT in destroy_converter_ex - we'll free it directly
		 * via app_ctx->npz_lut below
		 */
		destroy_converter_ex(app_ctx->converter, false);
		app_ctx->converter = NULL;

		/* Free filter if it exists and wasn't freed earlier */
		if (filter) {
			destroy_moving_average_filter(filter);
			filter = NULL;
		}
	}
#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
	/* Free NPZ-related resources - this is the only place we free the LUT */
	if (app_ctx->npz_lut) {
		destroy_lookup_table(app_ctx->npz_lut);
		app_ctx->npz_lut = NULL;
	}

	if (app_ctx->npz_array) {
		free_double_array(app_ctx->npz_array, app_ctx->npz_rows);
		app_ctx->npz_array = NULL;
		app_ctx->npz_rows = 0;
	}
#endif
	if (app_ctx->cherry_ctx) {
		cherry_destroy_sync(app_ctx->cherry_ctx);
		app_ctx->cherry_ctx = NULL;
	}

#ifdef CONFIG_CHERRY_CALIB_FOLDER
	if (app_ctx->params && app_ctx->params->config_path &&
	    app_ctx->country_calib) {
		cherry_calib_destroy(app_ctx->country_calib);
		app_ctx->country_calib = NULL;
	}
#endif

	return;
}

/* No additional check_calib_loaded needed for 360 AoA app as we always use util_calib_360_aoa */

static bool init_cherry(struct app_context *app_ctx)
{
	enum cherry_err err;
	enum qerr qerr;

	app_ctx->cherry_ctx = NULL;
	app_ctx->is_sip = false;
	app_ctx->is_package_id_known = false;
	app_ctx->device_id = 0;
	app_ctx->device_soi = 0;
	app_ctx->error = false;
	app_ctx->stop = false;
	app_ctx->deinit = false;
	app_ctx->nb_measurements = 0;
	app_ctx->has_ant_set = false;
	app_ctx->has_lut_set = false;
	app_ctx->calib = NULL;
	app_ctx->converter = NULL;
#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
	app_ctx->npz_lut = NULL;
	app_ctx->npz_array = NULL;
	app_ctx->npz_rows = 0;
#endif
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	app_ctx->country_calib = NULL;
#endif

	app_ctx->cherry_ctx =
		cherry_create(app_ctx->params->device, &core_cb, app_ctx);
	if (!app_ctx->cherry_ctx) {
		QLOGE("cherry_create failed");
		return false;
	}

	cherry_set_log_level(app_ctx->cherry_ctx, app_ctx->params->log_level,
			     CHERRY_LOG_MODULE_ALL);

	if ((err = cherry_get_device_info(app_ctx->cherry_ctx)) !=
	    CHERRY_ERR_NONE) {
		QLOGE("cherry_get_device_info failed with error %d", err);
		goto err;
	}

	/* Wait device info. */
	if ((qerr = qsemaphore_take(app_ctx->wait_sem, 3000))) {
		QLOGE("qsemaphore_take return %d", qerr);
		goto err;
	}

	if (!app_ctx->is_package_id_known) {
		QLOGE("package id is unknown");
		goto err;
	}

	/* Configure 360 AoA calibration */
	app_ctx->calib = &util_calib_360_aoa;

#ifdef CONFIG_CHERRY_CALIB_FOLDER
	if (app_ctx->params->config_path != NULL) {
		QLOGD("Apply calibration from config file %s",
		      app_ctx->params->config_path);
		app_ctx->country_calib =
			cherry_calib_folder_load(app_ctx->params->config_path,
						 app_ctx->params->country_code);
		if (!app_ctx->country_calib) {
			QLOGE("Loading country code files failed");
			goto err;
		}
		if ((err = cherry_set_calib(app_ctx->cherry_ctx,
					    app_ctx->country_calib)) !=
		    CHERRY_ERR_NONE) {
			QLOGE("cherry_set_calib_keys failed with error %d",
			      err);
			goto err;
		}
	} else {
#endif
		if (app_ctx->calib) {
			err = cherry_set_calib(app_ctx->cherry_ctx,
					       app_ctx->calib);
			if (err != CHERRY_ERR_NONE) {
				QLOGE("cherry_set_calib_keys failed with error %d",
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

static bool do_360_2d_aoa(struct app_context *app_ctx)
{
	struct cherry_fira_session *session = NULL;
	enum cherry_err err = CHERRY_ERR_NONE;
	struct app_360_2d_aoa_parameter *params;
	MovingAverageFilter *filter = NULL;
	struct cherry_common_diag_cfg config = {
		.aoa = true,
		.extra_status = false,
		.cirs = false,
		.emitter_addr = false,
		.cfo = false,
		.seg_metrics = false,
	};

	if (!app_ctx || !app_ctx->params) {
		QLOGE("Invalid app context");
		return false;
	}

	params = app_ctx->params;

	app_ctx->stop = false;
	app_ctx->deinit = false;
	app_ctx->error = false;
	app_ctx->nb_measurements = 0;
	app_ctx->converter = NULL;

	filter = create_moving_average_filter(50);

#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
	/* Create the PDOA to AOA converter, using NPZ file if provided */
	if (params->npz_file_path) {
		const char *array_name = params->npz_array_name ?
						 params->npz_array_name :
						 "arr_0";
		QLOGI("Loading LUT from NPZ file: %s (array: %s)",
		      params->npz_file_path, array_name);

		/* Use the new helper function that loads NPZ and creates converter in one step */
		app_ctx->converter =
			create_converter_from_npz(filter, params->npz_file_path,
						  array_name, 0.45, 0.45, 0.1);
		/*
		 * Store a reference to the LUT - memory now has single ownership in app_ctx->npz_lut
		 * and will be freed only in close_cherry()
		 */
		app_ctx->npz_lut = app_ctx->converter->lut;
		QLOGI("Created converter using NPZ LUT with %d rows, %d columns",
		      app_ctx->npz_lut->rows, app_ctx->npz_lut->cols);
	} else {
#endif
		/* Use the default hardcoded LUT */
		QLOGI("Using default torus_lut_ch%s LUT",
		      params->channel == 9 ? "9" : "5");
		app_ctx->converter = create_converter_from_array(
			filter,
			(params->channel == 9) ? torus_lut_ch9 : torus_lut_ch5,
			0.45, 0.45, 0.1);
#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
	}
#endif

	if (!app_ctx->converter) {
		QLOGE("Failed to create PDOAtoAOAConverter");
		destroy_moving_average_filter(filter);
		return false;
	}
	QLOGI("Starting 360 2D AoA measurement with %u measurements, %d ms intervals as %s on address %u",
	      params->max_nb_measurements, params->interval_ms,
	      params->is_controller ? "controller" : "controlee",
	      params->is_controller ? CONTROLLER_MAC_ADDRESS :
				      params->short_addr);

	/* Create FiRa session */
	if (params->is_controller) {
		params->short_addr = CONTROLLER_MAC_ADDRESS;
		session = cherry_fira_session_create_twr_controller(
			app_ctx->cherry_ctx, fira_cb, app_ctx, 0,
			params->interval_ms, controlee_addresses, 1,
			params->short_addr);
	} else {
		session = cherry_fira_session_create_twr_controlee(
			app_ctx->cherry_ctx, fira_cb, app_ctx, 0,
			params->interval_ms, CONTROLLER_MAC_ADDRESS,
			params->short_addr);
	}

	if (!session) {
		QLOGE("Failed to create FiRa session");
		return false;
	}

	/* Configure session for 360 AoA */

	/* Enable diagnostics for AoA data */
	err = cherry_fira_session_set_diagnostics(session, config);
	if (err) {
		QLOGE("cherry_fira_session_set_diagnostics failed with error %d.",
		      err);
		goto err;
	}

	/* Set number of measurements */
	err = cherry_fira_session_set_nb_measurement(
		session, params->max_nb_measurements);
	if (err) {
		QLOGE("cherry_fira_session_set_nb_measurement failed with error %d.",
		      err);
		goto err;
	}

	/* Set preamble code index */
	err = cherry_fira_session_set_preamble_code_index(
		session, params->preamble_code_index);
	if (err) {
		QLOGE("cherry_fira_session_set_preamble_code_index failed with error %d.",
		      err);
		goto err;
	}

	/* Enable/Disable RSSI report */
	if (params->report_rssi) {
		err = cherry_fira_session_set_report_rssi(session, 1);
		if (err) {
			QLOGE("cherry_fira_session_set_report_rssi failed with error %d.",
			      err);
			goto err;
		}
	}

	/* Set antenna set */
	err = cherry_fira_session_set_antenna(session, AOA_360_ANT_SET_ID);
	if (err) {
		QLOGE("cherry_fira_session_set_antenna failed with error %d.",
		      err);
		goto err;
	}

	/* Set retry count */
	err = cherry_fira_session_set_rr_retry(session, params->max_rr_retry);
	if (err) {
		QLOGE("cherry_fira_session_set_rr_retry failed with error %d.",
		      err);
		goto err;
	}

	/* Set result report config for AoA */
	err = cherry_fira_session_set_result_report_config(
		session, params->result_report_config);
	if (err) {
		QLOGE("cherry_fira_session_set_result_report_config failed with error %d.",
		      err);
		goto err;
	}

	/* Set PHY parameters if specified */
	if (params->phy_params) {
		err = cherry_fira_session_set_phy(session, params->phy_params);
		if (err) {
			QLOGE("cherry_fira_session_set_phy failed with error %d.",
			      err);
			goto err;
		}
	}

	if (params->channel != DEFAULT_RF_CHANNEL) {
		err = cherry_fira_session_set_channel(session, params->channel);
		if (err) {
			QLOGE("cherry_fira_session_set_channel failed with error %d.",
			      err);
			goto err;
		}
	}

	/* Start the session */
	QLOGI("Starting FiRa session for 360 2D AoA measurements...");
	err = cherry_fira_session_start(session);
	if (err) {
		QLOGE("cherry_fira_session_start failed with error %d.", err);
		goto err;
	}

	/* Wait until all measurements are done or an error occurs */
	while (!app_ctx->stop && !app_ctx->error) {
		qsemaphore_take(app_ctx->wait_sem, 100);
	}

err:
	/* Destroy the session */
	if (session) {
		cherry_fira_session_destroy(session);
	}

	/* Wait for session deinit */
	while (!app_ctx->deinit && !app_ctx->error) {
		qsemaphore_take(app_ctx->wait_sem, 100);
	}

	/* Clean up converter and filter resources */
	if (app_ctx->converter) {
		/*
		 * Store filter pointer before destroying converter
		 * The filter is created in this function and not needed elsewhere,
		 * so we own it and can free it directly
		 */
		MovingAverageFilter *filter = app_ctx->converter->filter;

		/* Set filter to NULL to prevent double-free in destroy_converter_ex */
		app_ctx->converter->filter = NULL;

		/*
		 * Destroy converter but don't free the LUT, as it's referenced by app_ctx->npz_lut
		 * and will be freed in close_cherry
		 */
		destroy_converter_ex(app_ctx->converter, false);
		app_ctx->converter = NULL;

		/* Free filter if it exists */
		if (filter) {
			destroy_moving_average_filter(filter);
			filter = NULL;
		}
	}

	return (err == CHERRY_ERR_NONE) ? true : false;
}

static int do_360_2d_aoa_app(struct app_360_2d_aoa_parameter *params)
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

	ret = do_360_2d_aoa(&app_ctx);

	close_cherry(&app_ctx);

	qsemaphore_deinit(app_ctx.wait_sem);
	qsemaphore_deinit(app_ctx.calib_check_sem);

	return (ret ? 0 : -1);
}

static struct app_360_2d_aoa_parameter DEFAULT_360_2D_AOA_PARAMS = {
	.is_controller = true,
	.max_nb_measurements = 50,
	.interval_ms = 200,
	.preamble_code_index = 10,
	.report_rssi = 0,
	.max_rr_retry = 0,
	.result_report_config = 0,
	.sts_config = 1,
	.short_addr = CONTROLEE_1_MAC_ADDRESS,
	.channel = DEFAULT_RF_CHANNEL,
	.phy_params = NULL,
	.device = "/dev/uci0",
	.log_level = CHERRY_LOG_LEVEL_WARN,
#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
	.npz_file_path = NULL,
	.npz_array_name = "arr_0",
#endif
#ifdef CONFIG_CHERRY_CALIB_FOLDER
	.country_code = NULL,
	.config_path = NULL,
#endif
};

int main_360_2d_aoa_app(int argc, char *argv[])
{
	struct app_360_2d_aoa_parameter params = DEFAULT_360_2D_AOA_PARAMS;

	if (!get_runtime_360_2d_aoa_app_param(argc, argv, &params))
		return -1;

	return do_360_2d_aoa_app(&params);
}

#ifndef CONFIG_CHERRY_EXAMPLES_ZEPHYR
int main(int argc, char *argv[])
{
	return main_360_2d_aoa_app(argc, argv);
}
#endif
