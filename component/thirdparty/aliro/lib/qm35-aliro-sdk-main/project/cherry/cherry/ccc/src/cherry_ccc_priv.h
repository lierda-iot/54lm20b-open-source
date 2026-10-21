/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include "cherry/cherry_ccc.h"
#include "cherry_session_manager.h"

#include <cherry/cherry.h>
#include <cherry/cherry_session.h>

/**
 * struct cherry_ccc_session - Cherry ccc session structure.
 * @ccc_cb: The CCC callback used to send an event to the applicative.
 * @session_base: The cherry_session will be used by the Cherry core.
*/
struct cherry_ccc_session {
	cherry_ccc_cb_t ccc_cb;
	struct cherry_session session_base;
};

void cherry_ccc_update_error_state(struct cherry_ccc_session *ctx,
				   enum cherry_err status_err);
