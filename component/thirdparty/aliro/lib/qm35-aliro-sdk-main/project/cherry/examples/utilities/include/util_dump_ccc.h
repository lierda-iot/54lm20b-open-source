/*
 * Public header for utilities for dumping different structures to a terminal.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <cherry/cherry_ccc.h>

void util_dump_session_ccc(const struct cherry_ccc_event *event,
			   uint32_t session_id);
