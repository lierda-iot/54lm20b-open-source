/*
 * Public header for utilities for dumping different structures to a terminal.
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <cherry/cherry_radar.h>

/**
 * MAX_ANTENNA - Maximum number of antennas supported.
 *
 * This macro defines the maximum number of antennas that can be used
 * in radar processing operations. It is used to allocate buffers and
 * define array sizes for antenna-related data str`uctures.
 */
#define MAX_ANTENNA 2

/**
 * util_dump_session_radar() - Print RADAR event data.
 * @event: RADAR event.
 * @file: if non null the file to write raw sweeps.
 * @buffer: A buffer used by this function to dump the CIRs data. This buffer
 *  must be long enough to contain a complete CIR in text form.
 * @first_frame: Set to true to add common additional dump information.
 *
 * Prints all content hidden under the given pointer
 * as well as recursively prints all nested fields.
 */
void util_dump_session_radar(const struct cherry_radar_event *event,
			     const char *file, char *buffer, bool first_frame);

/**
 * util_get_radar_antenna() - Extract antenna information from radar event.
 * @event: RADAR event structure containing antenna data.
 * @n_antenna: pointer to integer, returns the number of found antennas.
 * @antennas: array of uint8_t to store extracted antenna identifiers.
 *
 * This function extracts antenna information from a radar event. It populates
 * the provided antennas array with the antenna identifiers found in the event.
 *
 * Return: int - Success status (0) or error code.
 */
int util_get_radar_antenna(const struct cherry_radar_event *event,
			   int *n_antenna, uint8_t antennas[MAX_ANTENNA]);

/**
 * util_get_radar_feature() - Extract feature data from radar event.
 * @event: RADAR event structure containing the sweep data.
 * @sweep_id: identifier of the specific sweep to process.
 * @feature: array of floats to store the complex value.
 *
 * This function extracts feature data from a specific sweep within a radar event.
 * The feature array will contain 2 floating-point values representing the extracted
 * characteristics of the sweep as a complex number.
 *
 * Return: int - Success status (0) or error code.
 */
int util_get_radar_feature(const struct cherry_radar_event *event, int sweep_id,
			   float feature[2]);

/**
 * util_convert_cherry_event_2_float() - Convert radar event data to complex format.
 * @event: RADAR event structure containing the raw data.
 * @sweep_id: identifier of the specific sweep to convert.
 * @sweep: pointer to array of floats where converted sweep data will be stored.
 * @nb_sample_per_sweep: number of elements.
 *
 * This function converts raw radar event data into complex floating-point format.
 * It processes a specific sweep from the event and stores the converted values
 * in the provided sweep array.
 *
 * Return: int - Success status (0) or error code.
 */
int util_convert_cherry_event_2_float(const struct cherry_radar_event *event,
				      int sweep_id, float (*sweep)[2],
				      int nb_sample_per_sweep);

/**
 * util_dump_complex_float_2_py_format() - Dump complex float data in Python format.
 * @sweep: pointer to array of complex floats where each element contains real and imaginary parts.
 * @nb_sample_per_sweep: number of samples in the sweep data.
 * @file: pointer to file name where data should be written (NULL for stdout).
 * @prefix: String to prefix the dump.
 *
 * This function dumps complex float data in a Python-compatible format, where each complex number
 * is represented as "real+imaginaryj". The output format is: "CIR:real1+imag1j,real2+imag2j,...".
 *
 * If file is NULL or not specified, the output is printed to stdout. Otherwise, it writes to the
 * specified file in append mode. The function handles memory allocation for the output buffer
 * and properly formats the complex numbers.
 *
 * Return: void.
 */
void util_dump_complex_float_2_py_format(float (*sweep)[2],
					 int nb_sample_per_sweep,
					 const char *file, const char *prefix);

/**
 * util_get_radar_antenna_for_sweep() - Get antenna ID for a specific sweep
 * @event: RADAR event structure containing the raw data.
 * @sweep_id: identifier of the specific sweep to query.
 * @antenna_id: pointer to integer where antenna ID will be stored.
 *
 * This function retrieves the antenna identifier associated with a specific sweep
 * from the radar event data. It reads the metadata from the event structure to determine
 * which antenna was used for collecting the specified sweep data.
 *
 * The function validates that the sweep_id is within valid bounds and that the antenna_id
 * pointer is not NULL before attempting to retrieve the value.
 *
 * Return: int - Success status (0) or error code.
 */
int util_get_radar_antenna_for_sweep(const struct cherry_radar_event *event,
				     int sweep_id, int *antenna_id);
