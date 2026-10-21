/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

void shell_stop_and_uart_acquire(bool wait);
void shell_start_and_uart_release(bool wait);

int shell_uart_configure(uint32_t baudrate, bool use_rts_cts);
void vcom_segger_jlink_workaround(void);
