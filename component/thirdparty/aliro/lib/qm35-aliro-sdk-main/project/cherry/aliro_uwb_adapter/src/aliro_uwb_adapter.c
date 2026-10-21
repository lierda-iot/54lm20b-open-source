/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "aliro_log.h"
#include "aliro_uwb_adapter_private.h"

#include <aliro_uwb_adapter/aliro_uwb_adapter.h>
#include <cherry/cherry_ccc.h>
#include <qmalloc.h>
#include <string.h>

enum aliro_uwb_err cherry_err_to_aliro(enum cherry_err err)
{
	switch (err) {
	case CHERRY_ERR_NONE:
		return ALIRO_UWB_ERR_NONE;
	case CHERRY_ERR_INVALID_PARAMETER:
		return ALIRO_UWB_ERR_INVALID_PARAMETER;
	case CHERRY_ERR_UWBS_TIMEOUT:
		return ALIRO_UWB_ERR_UWBS_TIMEOUT;
	case CHERRY_ERR_INTERNAL:
		return ALIRO_UWB_ERR_INTERNAL;
	case CHERRY_ERR_SESSION_INIT:
		return ALIRO_UWB_ERR_SESSION_INIT;
	case CHERRY_ERR_SESSION_ACTIVE:
		return ALIRO_UWB_ERR_SESSION_ACTIVE;
	case CHERRY_ERR_SESSION_CONFIG:
		return ALIRO_UWB_ERR_SESSION_CONFIG;
	case CHERRY_ERR_SESSION_TYPE_NOT_SUPPORTED:
		return ALIRO_UWB_ERR_INTERNAL;
	}
	return ALIRO_UWB_ERR_INTERNAL;
}

enum aliro_uwb_err aliro_uwb_adapter_cp_caps(struct aliro_uwb_adapter *aliro_ctx,
					     struct cherry_core_event_device_capabilities *caps)
{
	struct cherry_ccc_capabilities *src_caps = caps->ccc_capabilities;
	struct cherry_ccc_capabilities *dst_caps = &aliro_ctx->ccc_caps;

	if (!src_caps) {
		QLOGE("The UWBS doesn't support Aliro/CCC.");
		return ALIRO_UWB_ERR_INTERNAL;
	}
	/* Copy the UWBS capabilities. */
	memcpy(dst_caps, src_caps, sizeof(*dst_caps));

	dst_caps->protocol_versions.items = qmalloc(sizeof(*dst_caps->protocol_versions.items) *
						    src_caps->protocol_versions.len);
	if (!dst_caps->protocol_versions.items) {
		goto error1;
	}
	memcpy(dst_caps->protocol_versions.items, src_caps->protocol_versions.items,
	       sizeof(*dst_caps->protocol_versions.items) * src_caps->protocol_versions.len);

	dst_caps->uwb_configs.items =
		qmalloc(sizeof(*dst_caps->uwb_configs.items) * src_caps->uwb_configs.len);
	if (!dst_caps->uwb_configs.items) {
		goto error2;
	}
	memcpy(dst_caps->uwb_configs.items, src_caps->uwb_configs.items,
	       sizeof(*dst_caps->uwb_configs.items) * src_caps->uwb_configs.len);

	dst_caps->pulse_shape_combos.items = qmalloc(sizeof(*dst_caps->pulse_shape_combos.items) *
						     src_caps->pulse_shape_combos.len);
	if (!dst_caps->pulse_shape_combos.items) {
		goto error3;
	}
	memcpy(dst_caps->pulse_shape_combos.items, src_caps->pulse_shape_combos.items,
	       sizeof(*dst_caps->pulse_shape_combos.items) * src_caps->pulse_shape_combos.len);

	return ALIRO_UWB_ERR_NONE;
error3:
	qfree(dst_caps->uwb_configs.items);
error2:
	qfree(dst_caps->protocol_versions.items);
error1:
	return ALIRO_UWB_ERR_INTERNAL;
}

static bool is_reader_config_valid(const struct aliro_uwb_adapter_reader_config *config)
{
	const struct aliro_uwb_preferred_hopping_configs *hopping_configs =
		&config->preferred_hopping_configs;

	if (hopping_configs->count == 0 ||
	    hopping_configs->count > ALIRO_UWB_ADAPTER_PREFERRED_HOP_CONFIG_MAX) {
		QLOGE("[%d, %d] hopping configuration(s) expected, %zu found.", 1,
		      ALIRO_UWB_ADAPTER_PREFERRED_HOP_CONFIG_MAX, hopping_configs->count);
		return false;
	}

	for (size_t i = 0; i < hopping_configs->count; i++) {
		if (hopping_configs->configs[i] == ALIRO_HOPPING_CONFIG_ADAPTIVE_DEFAULT ||
		    hopping_configs->configs[i] == ALIRO_HOPPING_CONFIG_CONTINUOUS_DEFAULT)
			return true;
	}
	QLOGE("At least 1 hopping config with default sequence must be provided.");
	return false;
}

struct aliro_uwb_adapter *
aliro_uwb_adapter_create_reader(struct cherry *cherry_ctx,
				struct cherry_core_event_device_capabilities *caps,
				struct aliro_uwb_adapter_reader_config *config)
{
	struct aliro_uwb_adapter *aliro_ctx;

	if (!cherry_ctx || !caps || !config) {
		QLOGE("Invalid parameters.");
		return NULL;
	}

	if (!is_reader_config_valid(config)) {
		QLOGE("Invalid reader configuration.");
		return NULL;
	}

	aliro_ctx = qcalloc(1, sizeof(struct aliro_uwb_adapter));
	if (!aliro_ctx)
		return NULL;

	aliro_ctx->cherry_ctx = cherry_ctx;
	aliro_ctx->config = config;

	if (aliro_uwb_adapter_cp_caps(aliro_ctx, caps) != ALIRO_UWB_ERR_NONE) {
		QLOGE("Failed to copy capabilities.");
		qfree(aliro_ctx);
		return NULL;
	}

	aliro_ctx->min_ran_multiplier = aliro_ctx->config->min_ran_multiplier >
							aliro_ctx->ccc_caps.minimum_ran_multiplier ?
						aliro_ctx->config->min_ran_multiplier :
						aliro_ctx->ccc_caps.minimum_ran_multiplier;

	aliro_ctx->diag_config = NULL;

	QLOGI("Aliro adapter created.");

	return aliro_ctx;
}

void aliro_uwb_adapter_set_diagnostics(struct aliro_uwb_adapter *aliro_ctx,
				       struct cherry_common_diag_cfg config)
{
	if (!aliro_ctx) {
		return;
	}

	/* Allow multiple set_diagnostics calls, first one allocates and all subsequent ones
	will just write over the previous config. */
	if (!aliro_ctx->diag_config) {
		aliro_ctx->diag_config = qmalloc(sizeof(config));
	}

	memcpy(aliro_ctx->diag_config, &config, sizeof(config));
}

void aliro_uwb_adapter_destroy(struct aliro_uwb_adapter *aliro_ctx)
{
	if (!aliro_ctx)
		return;

	qfree(aliro_ctx->ccc_caps.protocol_versions.items);
	qfree(aliro_ctx->ccc_caps.uwb_configs.items);
	qfree(aliro_ctx->ccc_caps.pulse_shape_combos.items);

	if (aliro_ctx->diag_config)
		qfree(aliro_ctx->diag_config);

	qfree(aliro_ctx);
}
