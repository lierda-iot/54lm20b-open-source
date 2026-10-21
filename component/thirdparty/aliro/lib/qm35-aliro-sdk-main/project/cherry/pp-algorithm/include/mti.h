/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once
#include "qmalloc.h"

#include <math.h>

/**
 * struct mti_context - MTI processing context.
 *
 * Opaque structure that maintains internal state for MTI processing operations.
 * Users should not access the members of this structure directly.
 */
struct mti_context;

/**
 * mti_context_init() - Initialize MTI processing context.
 * @nb_sample_per_sweep: Number of sample per sweep to allocate for processing.
 *
 * Initializes a new MTI processing context with specified memory allocation.
 *
 * Return: Pointer to newly initialized mti_context structure, or NULL on failure.
 */
struct mti_context *mti_context_init(int nb_sample_per_sweep);

/**
 * mti_context_free() - Free MTI processing context.
 * @ctx: MTI processing context to free (may be NULL).
 *
 * Frees all resources associated with the MTI context. If ctx is NULL, no
 * action is taken.
 */
void mti_context_free(struct mti_context *ctx);

/**
 * mti_process_sweep() - Process a single sweep of input samples using MTI algorithm.
 * @input_sample: Array of complex samples to process, size [nb_sample_per_sweep][2].
 * @nb_sample_per_sweep: Number of samples per sweep.
 * @ctx: MTI processing context containing internal state and memory buffers.
 * @filtered_sweep: Output array where filtered samples are stored, size [nb_sample_per_sweep][2].
 * @feature: Feature vector used for classification and center update.
 *
 * This function processes a single sweep of input samples using an adaptive filtering
 * approach based on two learned class centers. It classifies the current sweep as belonging
 * to either class 0 or class 1, then applies an adaptive filter to update the corresponding
 * memory buffer and produce filtered output.
 *
 * The classification is performed by computing Euclidean distances between the feature vector
 * and the stored class centers. The learning rate (mu) is dynamically adjusted based on the
 * number of samples processed for each class.
 *
 * Return: 0 on success.
 */
int mti_process_sweep(float (*input_sample)[2], int nb_sample_per_sweep, struct mti_context *ctx,
                      float (*filtered_sweep)[2], float feature[2]);
