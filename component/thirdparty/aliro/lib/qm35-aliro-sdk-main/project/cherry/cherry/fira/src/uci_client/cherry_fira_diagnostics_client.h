/*
 * Header file for fira diagnostics client
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <cherry/cherry_common.h>
#include <uci/uci_message.h>
#include <uci/uci_unit_converter.h>

struct diagnostic_info {
	uint32_t session_handle;
	struct cherry_common_diag_report *data;
};

/**
 * typedef cherry_uci_client_fira_diag_notification_cb_t - Diagnostics notification callback type.
 *
 * @results: Diagnostics results.
 * @user_data: User data pointer given to cherry_uci_client_fira_open.
 *
 * Return: None.
 */
typedef void (*cherry_uci_client_fira_diag_notification_cb_t)(
	struct diagnostic_info *results, void *user_data);

/**
 * cherry_uci_client_fira_diag_free_base_report - Free base memory allocated in report notification.
 *
 * @ntf:Pointer to report notifification to free. Report remains allocated.
 *
 * Return: None.
 */
void cherry_uci_client_fira_diag_free_base_report(struct diagnostic_info *diag);

/**
 * cherry_uci_client_fira_diag_alloc_data_report - Allocates memory for diagnostic notification data.
 *
 * @diag: Pointer to the diagnostic notification structure.
 * @num_reports: Number of frame reports to allocate space for.
 *
 * Return: QERR_SUCCESS on successful allocation, error code otherwise.
 */
enum qerr
cherry_uci_client_fira_diag_alloc_data_report(struct diagnostic_info *diag,
					      uint8_t num_reports);

/**
 * cherry_uci_client_fira_diag_free_data_report - Free memory allocated for diagnostic data.
 *
 * @data: Pointer to the diagnostic data to free.
 *
 * Return: None.
 */
void cherry_uci_client_fira_diag_free_data_report(
	struct cherry_common_diag_report *data);

/**
 * cherry_uci_client_fira_diag_process_frame_reports - Processes diagnostic frame reports from message parser.
 *
 * @diag_report: Pointer to the diagnostic notification structure to fill.
 * @parser: Message parser containing the frame report data.
 *
 * Return: QERR_SUCCESS on successful processing, error code otherwise.
 */
enum qerr cherry_uci_client_fira_diag_process_frame_reports(
	struct diagnostic_info *diag, struct uci_message_parser *parser);
