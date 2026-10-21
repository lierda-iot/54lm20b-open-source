/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <qsemaphore.h>
#include <stdint.h>

struct cherry_ccc_context {
	struct uci *uci;
	struct qsemaphore *sem_response;
	uint8_t response_status;
};

void cherry_uci_ccc_client_set_rsp(struct cherry_ccc_context *context,
				   const enum uci_status_code status);
enum uci_status_code
cherry_uci_ccc_client_wait_rsp(struct cherry_ccc_context *context);
