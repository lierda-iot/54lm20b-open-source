/*
 * Public header for utilities for dumping different structures to a terminal.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <cherry/cherry_fira.h>

/**
 * util_dump_twr_range_report() - Print TWR measurements report.
 * @cur_meas: TWR measurements report.
 *
 * Prints all content hidden under the given pointer
 * as well as recursively prints all nested fields.
 */
void util_dump_twr_range_report(
	const struct cherry_fira_session_twr_measurements *cur_meas);

/**
 * util_dump_dt_tag_report() - Print DT-TAG report.
 * @cur_meas: DT-TAG report.
 *
 * Prints all content hidden under the given pointer
 * as well as recursively prints all nested fields.
 */
void util_dump_dt_tag_report(
	const struct cherry_fira_session_dt_tag_measurements *cur_meas);

/**
 * util_dump_location() - Print a location.
 * @location: Location.
 *
 * Prints the location
 */
void util_dump_location(struct cherry_fira_anchor_location location);

/**
 * util_dump_session_fira() - Print FiRa event data.
 * @event: FiRa event.
 * @session_id: ID of the session for logs.
 *
 * Prints all content hidden under the given pointer
 * as well as recursively prints all nested fields.
 */
void util_dump_session_fira(const struct cherry_fira_event *event,
			    uint32_t session_id);

/**
 * util_dump_anchor_parameters() - Output round configurations for an anchor.
 * @round_config: Pointer to round configuration(s).
 * @n_rounds: Number of round configuration to go through.
 *
 * Prints all information on each round configurations.
 */
void util_dump_anchor_parameters(
	const struct cherry_fira_anchor_round_config *round_conf, int n_rounds);
