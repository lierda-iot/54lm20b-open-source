/*
 * Header file for AOA algorithm functionality
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#ifndef AOA_ALGORITHM_H
#define AOA_ALGORITHM_H

// Include common parameters and structures
#include "common_params.h"

// Include standard headers
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

// Function prototypes for filter operations
MovingAverageFilter *create_moving_average_filter(int buffer_size);
void destroy_moving_average_filter(MovingAverageFilter *filter);
void moving_average_filter_apply(MovingAverageFilter *filter, PDOAs *input, PDOAs *output);

// Function prototypes for lookup table operations
LookupTable *create_lookup_table_from_array(const double array[LUT_ROWS][LUT_COLS]);
LookupTable *create_lookup_table_from_npz(const char *filepath, const char *array_name);
void destroy_lookup_table(LookupTable *lut);

// Function prototypes for converter operations
PDOAtoAOAConverter *create_converter_from_array(MovingAverageFilter *filter,
                                                const double lut[LUT_ROWS][LUT_COLS],
                                                double pdoa1_weight, double pdoa2_weight,
                                                double pdoa3_weight);
PDOAtoAOAConverter *create_converter_from_npz(MovingAverageFilter *filter, const char *filepath,
                                              const char *array_name, double pdoa1_weight,
                                              double pdoa2_weight, double pdoa3_weight);
void destroy_converter(PDOAtoAOAConverter *converter);
void destroy_converter_ex(PDOAtoAOAConverter *converter, bool free_lut);
int get_aoa(PDOAtoAOAConverter *converter, PDOAs *pdoas);

#endif /* AOA_ALGORITHM_H */
