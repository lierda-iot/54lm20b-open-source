/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <mti.h>

#define MU_ZERO 0.1f

struct complex_float
{
    float real;
    float imag;
};

struct mti_context
{
    struct complex_float *memory_1;
    struct complex_float *memory_2;
    int nb_sample_per_sweep;
    int index_1;
    int index_2;
    struct complex_float center_1;
    struct complex_float center_2;
    int count_1;
    int count_2;
};

struct mti_context *mti_context_init(int nb_sample_per_sweep)
{
    struct mti_context *ctx  = qmalloc(sizeof(struct mti_context));
    ctx->nb_sample_per_sweep = nb_sample_per_sweep;
    ctx->memory_1            = qcalloc(nb_sample_per_sweep, sizeof(struct complex_float));
    ctx->memory_2            = qcalloc(nb_sample_per_sweep, sizeof(struct complex_float));
    ctx->index_1             = 0;
    ctx->index_2             = 0;
    ctx->center_1            = (struct complex_float){0.0f, 0.0f};
    ctx->center_2            = (struct complex_float){0.0f, 0.0f};
    ctx->count_1             = 0;
    ctx->count_2             = 0;
    return ctx;
}

void mti_context_free(struct mti_context *ctx)
{
    if (ctx)
    {
        qfree(ctx->memory_1);
        qfree(ctx->memory_2);
        qfree(ctx);
    }
}

struct complex_float complex_add(struct complex_float a, struct complex_float b)
{
    struct complex_float result;
    result.real = a.real + b.real;
    result.imag = a.imag + b.imag;
    return result;
}

struct complex_float complex_sub(float real, float imag, struct complex_float b)
{
    struct complex_float result;
    result.real = real - b.real;
    result.imag = imag - b.imag;
    return result;
}

struct complex_float complex_mul_scalar(struct complex_float a, float scalar)
{
    struct complex_float result;
    result.real = a.real * scalar;
    result.imag = a.imag * scalar;
    return result;
}

int mti_process_sweep(float (*input_sample)[2], int nb_sample_per_sweep, struct mti_context *ctx,
                      float (*filtered_sweep)[2], float feature[2])
{
    int class_label;
    if (ctx->count_1 == 0)
    {
        class_label        = 0;
        ctx->center_1.real = feature[0];
        ctx->center_1.imag = feature[1];
        ctx->count_1       = 1;
    }
    else if (ctx->count_2 == 0)
    {
        class_label        = 1;
        ctx->center_2.real = feature[0];
        ctx->center_2.imag = feature[1];
        ctx->count_2       = 1;
    }
    else
    {
        float dist1 =
            pow(feature[0] - ctx->center_1.real, 2) + pow(feature[1] - ctx->center_1.imag, 2);
        float dist2 =
            pow(feature[0] - ctx->center_2.real, 2) + pow(feature[1] - ctx->center_2.imag, 2);

        class_label = (dist1 < dist2) ? 0 : 1;
    }

    if (class_label == 0)
    {
        float mu = fmaxf(MU_ZERO, 1.0f / (ctx->index_1 + 1));
        ctx->count_1++;
        ctx->center_1.real = (feature[0] - ctx->center_1.real) / ctx->count_1;
        ctx->center_1.imag = (feature[1] - ctx->center_1.imag) / ctx->count_1;

        for (int i = 0; i < nb_sample_per_sweep; i++)
        {
            struct complex_float result;
            struct complex_float diff =
                complex_sub(input_sample[i][0], input_sample[i][1], ctx->memory_1[i]);
            struct complex_float scaled_diff = complex_mul_scalar(diff, mu);
            result                           = complex_add(ctx->memory_1[i], scaled_diff);
            ctx->memory_1[i]                 = result;
            filtered_sweep[i][0]             = result.real;
            filtered_sweep[i][1]             = result.imag;
        }
        ctx->index_1++;
    }
    else
    {
        float mu = fmaxf(MU_ZERO, 1.0f / (ctx->index_2 + 1));
        ctx->count_2++;
        ctx->center_2.real = (feature[0] - ctx->center_2.real) / ctx->count_1;
        ctx->center_2.imag = (feature[1] - ctx->center_2.imag) / ctx->count_1;
        for (int i = 0; i < nb_sample_per_sweep; i++)
        {
            struct complex_float result;
            struct complex_float diff =
                complex_sub(input_sample[i][0], input_sample[i][1], ctx->memory_2[i]);
            struct complex_float scaled_diff = complex_mul_scalar(diff, mu);
            result                           = complex_add(ctx->memory_2[i], scaled_diff);
            ctx->memory_2[i]                 = result;
            filtered_sweep[i][0]             = result.real;
            filtered_sweep[i][1]             = result.imag;
        }
        ctx->index_2++;
    }

    return 0;
}
