/*
 * Header file for uci ccc client
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#ifndef CHERRY_CCC_CLIENT_H
#define CHERRY_CCC_CLIENT_H

#include "cherry_session_client.h"

#include <cherry/cherry_ccc.h>
#include <stdbool.h>
#include <stdint.h>
#include <uci/uci.h>

struct cherry_ccc_context;

/**
 * cherry_uci_client_ccc_open() - Initialize the internal resources of the client.
 *
 * @context: CCC context to initialize.
 * @uci: UCI Core context.
 *
 * Return: QERR_SUCCESS or error.
 */
enum qerr cherry_uci_client_ccc_open(struct cherry_ccc_context **context,
				     struct uci *uci);

/**
 * cherry_uci_client_ccc_close() - Free all internal resources of the client.
 *
 * @context: CCC context to free.
 */
void cherry_uci_client_ccc_close(struct cherry_ccc_context *context);

/**
 * cherry_uci_client_ccc_free_data_controller_report() - Free data memory allocated for controller in report notification.
 *
 * @report: Pointer to report notifification data to free.
 */
void cherry_uci_client_ccc_free_data_controller_report(
	struct cherry_ccc_controller_session_report *controller_report);

/**
 * cherry_uci_client_ccc_free_data_controlee_report() - Free data memory allocated for controlee in report notification.
 *
 * @report: Pointer to report notifification data to free.
 */
void cherry_uci_client_ccc_free_data_controlee_report(
	struct cherry_ccc_controlee_session_report *controlee_report);

/**
 * cherry_uci_client_parse_ccc_controller_measurements() - Parse CCC controller measurements.
 * @data: Notification genereic data.
 * @twr_results: Pointer to structure to fill in.
 * @aliro: true if measurements is Aliro type.
 *
 * Return: UCI_STATUS_OK or error.
 */
enum qerr cherry_uci_client_parse_ccc_controller_measurements(
	const struct session_ranging_data *data,
	struct cherry_ccc_controller_session_report *controller_report,
	bool aliro);

/**
 * cherry_uci_client_parse_ccc_controlee_measurements() - Parse CCC controlee measurements.
 * @data: Notification genereic data.
 * @twr_results: Pointer to structure to fill in.
 * @aliro: true if measurements is Aliro type.
 *
 * Return: UCI_STATUS_OK or error.
 */
enum qerr cherry_uci_client_parse_ccc_controlee_measurements(
	const struct session_ranging_data *data,
	struct cherry_ccc_controlee_session_report *controlee_report,
	bool aliro);

#endif /* CHERRY_CCC_CLIENT_H */
