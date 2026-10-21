/*
 * Common parameters and structures used across the AOA algorithm implementation
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#ifndef COMMON_PARAMS_H
#define COMMON_PARAMS_H

#include <qmalloc.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

/* Constants */
#define PI              3.14159265358979323846
#define PI_2            1.57079632679489661923
#define PI2             6.28318530717958647692
#define DEG_TO_RAD      (PI / 180.0)
#define RAD_TO_DEG      (180.0 / PI)
#define MAX_BUFFER_SIZE 50
#define LUT_ROWS        73 // Adjust based on actual lookup table size
#define LUT_COLS        4  // Assuming [AOA, PDOA1, PDOA2, PDOA3]

/* Structure for PDOAs (Phase Difference Of Arrival ) */
typedef struct
{
    double pdoa1;
    double pdoa2;
    double pdoa3;
} PDOAs;

/* Structure for circular mean calculation */
typedef struct
{
    double sum_sin;
    double sum_cos;
    int count;
} CircularMean;

/* Moving Average Filter implementation */
typedef struct
{
    PDOAs buffer[MAX_BUFFER_SIZE];
    int buffer_size;
    int current_index;
    int max_size;
} MovingAverageFilter;

/* Lookup table structure */
typedef struct
{
    double *data; // Flattened array of size rows * cols
    int rows;
    int cols;
} LookupTable;

/* PDOA to AOA converter structure */
typedef struct
{
    MovingAverageFilter *filter;
    LookupTable *lut;
    double weights[3];
} PDOAtoAOAConverter;

#endif /* COMMON_PARAMS_H */
