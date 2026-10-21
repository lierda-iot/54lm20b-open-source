/*
 * Implementation of the AOA algorithm and utility functions
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "aoa_algorithm.h"

#include "npz_converter.h"

#include <fcntl.h>
#include <math.h>
#include <qmalloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static CircularMean init_circular_mean(void)
{
    CircularMean cm;
    cm.sum_sin = 0.0;
    cm.sum_cos = 0.0;
    cm.count   = 0;
    return cm;
}

static double circular_mean(CircularMean *cm)
{
    double mean_sin, mean_cos, angle_rad;
    if (cm->count == 0)
        return 0.0;

    mean_sin = cm->sum_sin / cm->count;
    mean_cos = cm->sum_cos / cm->count;

    // Convert back to angle in radians
    angle_rad = atan2(mean_sin, mean_cos);

    // Normalize to [0, 2*PI)
    if (angle_rad < 0)
        angle_rad += PI2;

    return angle_rad;
}

static void add_angle_rad(CircularMean *cm, double rad_angle)
{
    cm->sum_sin += sin(rad_angle);
    cm->sum_cos += cos(rad_angle);
    cm->count++;
}

static double get_weighted_diff(double lut_pdoa, double filtered_pdoa, double weight)
{
    double diff, norm_diff, trans_diff;

    diff = lut_pdoa - filtered_pdoa;

    norm_diff = fmod(diff, 360.0);
    if (norm_diff < 0)
        norm_diff += 360.0;

    trans_diff = (norm_diff > 180.0) ? (360.0 - norm_diff) : norm_diff;

    return trans_diff * weight;
}

MovingAverageFilter *create_moving_average_filter(int buffer_size)
{
    MovingAverageFilter *filter = (MovingAverageFilter *)qmalloc(sizeof(MovingAverageFilter));
    if (!filter)
        return NULL;

    if (buffer_size <= 0)
        return NULL;

    filter->buffer_size   = 0;
    filter->current_index = 0;
    filter->max_size      = (buffer_size > MAX_BUFFER_SIZE) ? MAX_BUFFER_SIZE : buffer_size;

    for (int i = 0; i < MAX_BUFFER_SIZE; i++)
    {
        filter->buffer[i] = (PDOAs){0.0, 0.0, 0.0};
    }
    return filter;
}

void moving_average_filter_apply(MovingAverageFilter *filter, PDOAs *input, PDOAs *output)
{
    CircularMean cm_pdoa1 = init_circular_mean();
    CircularMean cm_pdoa2 = init_circular_mean();
    CircularMean cm_pdoa3 = init_circular_mean();

    filter->buffer[filter->current_index] = *input;
    filter->current_index                 = (filter->current_index + 1) % filter->max_size;

    if (filter->buffer_size < filter->max_size)
    {
        filter->buffer_size++;
    }

    if (filter->buffer_size > 0)
    {
        for (int i = 0; i < filter->buffer_size; i++)
        {
            add_angle_rad(&cm_pdoa1, filter->buffer[i].pdoa1 * DEG_TO_RAD);
            add_angle_rad(&cm_pdoa2, filter->buffer[i].pdoa2 * DEG_TO_RAD);
            add_angle_rad(&cm_pdoa3, filter->buffer[i].pdoa3 * DEG_TO_RAD);
        }

        output->pdoa1 = circular_mean(&cm_pdoa1) * RAD_TO_DEG;
        output->pdoa2 = circular_mean(&cm_pdoa2) * RAD_TO_DEG;
        output->pdoa3 = circular_mean(&cm_pdoa3) * RAD_TO_DEG;
    }
    else
    {
        *output = *input;
    }
}

void destroy_moving_average_filter(MovingAverageFilter *filter)
{
    if (filter)
    {
        qfree(filter);
    }
}

LookupTable *create_lookup_table_from_array(const double array[LUT_ROWS][LUT_COLS])
{
    LookupTable *lut = (LookupTable *)qmalloc(sizeof(LookupTable));
    if (!lut)
        return NULL;

    lut->rows = LUT_ROWS;
    lut->cols = LUT_COLS; /* [AOA, PDOA1, PDOA2, PDOA3] format */

    lut->data = (double *)qmalloc(lut->rows * lut->cols * sizeof(double));
    if (!lut->data)
    {
        qfree(lut);
        return NULL;
    }

    for (int i = 0; i < lut->rows; i++)
    {
        for (int j = 0; j < lut->cols; j++)
        {
            lut->data[i * lut->cols + j] = array[i][j];
        }
    }

    return lut;
}

void destroy_lookup_table(LookupTable *lut)
{
    if (lut)
    {
        if (lut->data)
        {
            qfree(lut->data);
        }
        qfree(lut);
    }
}

PDOAtoAOAConverter *create_converter_from_array(MovingAverageFilter *filter,
                                                const double lut[LUT_ROWS][LUT_COLS],
                                                double pdoa1_weight, double pdoa2_weight,
                                                double pdoa3_weight)
{
    PDOAtoAOAConverter *converter = (PDOAtoAOAConverter *)qmalloc(sizeof(PDOAtoAOAConverter));
    if (!converter)
        return NULL;

    converter->filter = filter;
    converter->lut    = create_lookup_table_from_array(lut);
    if (!converter->lut)
    {
        qfree(converter);
        return NULL;
    }
    converter->weights[0] = pdoa1_weight;
    converter->weights[1] = pdoa2_weight;
    converter->weights[2] = pdoa3_weight;

    return converter;
}

PDOAtoAOAConverter *create_converter_from_npz(MovingAverageFilter *filter, const char *filepath,
                                              const char *array_name, double pdoa1_weight,
                                              double pdoa2_weight, double pdoa3_weight)
{
    LookupTable *lut = create_lookup_table_from_npz(filepath, array_name);
    PDOAtoAOAConverter *converter;

    if (!lut)
        return NULL;

    converter = (PDOAtoAOAConverter *)qmalloc(sizeof(PDOAtoAOAConverter));
    if (!converter)
    {
        destroy_lookup_table(lut);
        return NULL;
    }

    converter->filter     = filter;
    converter->lut        = lut;
    converter->weights[0] = pdoa1_weight;
    converter->weights[1] = pdoa2_weight;
    converter->weights[2] = pdoa3_weight;

    return converter;
}

void destroy_converter_ex(PDOAtoAOAConverter *converter, bool free_lut)
{
    if (converter)
    {
        if (converter->lut && free_lut)
        {
            destroy_lookup_table(converter->lut);
            converter->lut = NULL;
        }
        qfree(converter);
    }
}

void destroy_converter(PDOAtoAOAConverter *converter)
{
    destroy_converter_ex(converter, true);
}

int get_aoa(PDOAtoAOAConverter *converter, PDOAs *pdoas)
{
    double min_rms       = INFINITY;
    PDOAs filtered_pdoas = {0.0, 0.0, 0.0};
    int best_index       = 0;
    double lut_pdoa1 = 0.0, lut_pdoa2 = 0.0, lut_pdoa3 = 0.0;
    double weighted_diff1 = 0.0, weighted_diff2 = 0.0, weighted_diff3 = 0.0;
    double rms = 0.0;

    moving_average_filter_apply(converter->filter, pdoas, &filtered_pdoas);

    for (int i = 0; i < converter->lut->rows; i++)
    {
        lut_pdoa1 = converter->lut->data[i * converter->lut->cols + 1];
        lut_pdoa2 = converter->lut->data[i * converter->lut->cols + 2];
        lut_pdoa3 = converter->lut->data[i * converter->lut->cols + 3];

        weighted_diff1 = get_weighted_diff(lut_pdoa1, filtered_pdoas.pdoa1, converter->weights[0]);
        weighted_diff2 = get_weighted_diff(lut_pdoa2, filtered_pdoas.pdoa2, converter->weights[1]);
        weighted_diff3 = get_weighted_diff(lut_pdoa3, filtered_pdoas.pdoa3, converter->weights[2]);

        rms = sqrt((weighted_diff1 * weighted_diff1 + weighted_diff2 * weighted_diff2 +
                    weighted_diff3 * weighted_diff3) /
                   3.0);

        if (rms < min_rms)
        {
            min_rms    = rms;
            best_index = i;
        }
    }

    return converter->lut->data[best_index * converter->lut->cols];
}
