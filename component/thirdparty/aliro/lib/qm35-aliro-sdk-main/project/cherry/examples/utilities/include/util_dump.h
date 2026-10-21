/*
 * Public header for utilities for dumping different structures to a terminal.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <cherry/cherry.h>
#include <cherry/cherry_common.h>

/**
 * frame_status_to_str() - Get frame status string.
 * @status: Frame status.
 *
 * Returns: a string representation of the frame status.
 */
const char *frame_status_to_str(enum cherry_common_frame_status status);

/**
 * util_dump_nlos() - Print NLOS information.
 * @nlos: NLOS value.
 *
 * Prints the NLOS value.
 */
void util_dump_nlos(uint8_t nlos);

/**
 * util_dump_rssi() - Print RSSI information.
 * @rssi: RSSI value.
 *
 * Prints the RSSI value in dBm.
 */
void util_dump_rssi(uint8_t rssi);

/**
 * util_dump_diagnostic() - Print diagnostic report.
 * @diagnostic: Diagnostic report.
 *
 * Prints all content hidden under the given pointer
 * as well as recursively prints all nested fields.
 */
void util_dump_diagnostic(const struct cherry_common_diag_report *diagnostic);

/**
 * util_dump_core_event() - Print core event data.
 * @event: Cherry core event.
 *
 * Prints all content hidden under the given pointer
 * as well as recursively prints all nested fields.
 */
void util_dump_core_event(const struct cherry_core_event *event);

/**
 * util_dump_calib() - Print calibrations data.
 * @calib: Pointer to calibration's structure.
 *
 * Prints keys' names and values.
 */
void util_dump_calib(const struct cherry_calib *calib);
