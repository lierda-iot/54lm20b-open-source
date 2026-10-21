/*
 * Header file for diagnostic session client
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <cherry/cherry_common.h>
#include <uci/uci_message.h>
#include <uci/uci_unit_converter.h>

struct session_diag_ntf {
	uint32_t session_handle;
	struct cherry_common_diag_report *data;
};

/**
 * cherry_uci_client_session_diag_free_base_report - Free base memory allocated in report notification.
 *
 * @ntf:Pointer to report notifification to free. Report remains allocated.
 *
 * Return: Nothing.
 */
void cherry_uci_client_session_diag_free_base_report(
	struct session_diag_ntf *ntf);

/**
 * session_diag_ntf_get_session_handle - Gets the id of the session.
 *
 * @ntf: The notification containing the information
 *
 * Return: The id of the session.
 */
uint32_t
session_diag_ntf_get_session_handle(const struct session_diag_ntf *ntf);

/**
 * session_diag_ntf_get_diag_report - Gets the diagnostics report.
 *
 * @ntf: The notification containing the information.
 *
 * Return: Reference on diagnostics report structure.
 */
struct cherry_common_diag_report *
session_diag_ntf_get_diag_report(const struct session_diag_ntf *ntf);

/**
 * typedef cherry_uci_client_session_diag_ntf_cb_t - Diagnostics notification callback type.
 *
 * @data: Diagnostics data structure.
 *
 * Return: Nothing.
 */
typedef void (*cherry_uci_client_session_diag_ntf_cb_t)(
	const struct session_diag_ntf *data, void *user_data);

/**
 * cherry_uci_client_session_diag_alloc_data_report - Allocates memory for diagnostic notification data.
 *
 * @diag_ntf: Pointer to the diagnostic notification structure.
 * @num_reports: Number of frame reports to allocate space for.
 *
 * Return: QERR_SUCCESS on successful allocation, error code otherwise.
 */
enum qerr cherry_uci_client_session_diag_alloc_data_report(
	struct session_diag_ntf *diag_ntf, uint8_t num_reports);

/**
 * cherry_uci_client_session_diag_free_data_report - Free memory allocated for diagnostic data.
 *
 * @data: Pointer to the diagnostic data to free.
 *
 * Return: Nothing.
 */
void cherry_uci_client_session_diag_free_data_report(
	struct cherry_common_diag_report *data);

/**
 * cherry_uci_client_session_diag_process_frame_reports - Processes diagnostic frame reports from message parser.
 *
 * @diag_report: Pointer to the diagnostic notification structure to fill.
 * @parser: Message parser containing the frame report data.
 *
 * Return: QERR_SUCCESS on successful processing, error code otherwise.
 */
enum qerr cherry_uci_client_session_diag_process_frame_reports(
	struct session_diag_ntf *diag_report,
	struct uci_message_parser *parser);
