/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup aliro_disambiguation_defines Aliro Disambiguation Defines
 * @brief Defines used and exported by the aliro disambiguation algorithm.
 * @{
 */

/** Maximum number of sessions. */
#define ALIRO_DISAMBIGUATION_NB_SESSION_MAX 5
/** Maximum number of measurements saved. */
#define ALIRO_DISAMBIGUATION_WINDOW_SIZE 40
/** Number of bytes per sample in radar data (3 for real, 3 for imaginary). */
#define ALIRO_DISAMBIGUATION_BYTES_PER_SAMPLE 6
/** Number of samples per sweep (32 taps). */
#define ALIRO_DISAMBIGUATION_SAMPLES_PER_SWEEP 32
/** Size of CIR buffer (ALIRO_DISAMBIGUATION_SAMPLES_PER_SWEEP
 *                      * ALIRO_DISAMBIGUATION_BYTES_PER_SAMPLE). */
#define ALIRO_DISAMBIGUATION_CIR_SIZE 192

/** @} */

/**
 * aliro_disambiguation_init_processing() - Initialize the disambiguation algorithm.
 *
 * Among other initializations, this function allocates 2 mutexes.
 *
 * Returns:
 *  - 0 on success
 *  - -1 on failure, in this case, the algorithm is not initialized
 *    and allocated resources are freed.
 */
int aliro_disambiguation_init_processing(void);

/**
 * aliro_disambiguation_deinit_processing() - Deinitialize the disambiguation algorithm.
 *
 * Cleans up resources allocated by aliro_disambiguation_init_processing().
 */
void aliro_disambiguation_deinit_processing(void);

/**
 * aliro_disambiguation_reset_session() - Reset a disambiguation session.
 * @session_idx: session index.
 *
 * Returns:
 *  - 0 on success
 *  - -1 on failure, in this case, the session is not reset.
 */
int aliro_disambiguation_reset_session(uint8_t session_idx);

/**
 * aliro_disambiguation_put_cir_buffer() - Put CIR data to the algo.
 * @data: pointer to the CIR data, which is an array of ALIRO_DISAMBIGUATION_CIR_SIZE bytes.
 * @size: size of the data, should be ALIRO_DISAMBIGUATION_CIR_SIZE bytes.
 *
 * In order for the algorithm to work properly, this function should be called at each radar
 * measurement with the latest CIR data. The radar period must be 48 ms.
 * Data are copied into internal buffer, so the caller can free or reuse the data buffer
 * after this function returns.
 *
 * Returns:
 *  - 0 on success
 *  - -1 if size is not ALIRO_DISAMBIGUATION_CIR_SIZE bytes
 *  - -2 if it failed to lock internal mutex
 */
int aliro_disambiguation_put_cir_buffer(uint8_t *data, uint16_t size);

/**
 * aliro_disambiguation_put_distance_data() - Put distance to the algo.
 * @distance: distance in cm.
 * @session_idx: session index.
 * @error: whether there is an error in the distance measurement.
 * @ran_multiplier: The Aliro ranging multiplier used for the session.
 *
 * The ranging multiplier is necessary for timing synchronization between radar and ranging data.
 *
 * Returns:
 *  - 0 on success
 *  - -1 on failure
 */
int aliro_disambiguation_put_distance_data(uint16_t distance,
					   uint8_t session_idx, bool error,
					   uint8_t ran_multiplier);

/**
 * aliro_disambiguation_get_last_distance_data() - Get the last distance data for a session.
 * @session_idx: session index.
 *
 * Returns:
 *  - distance in cm on success
 *  - 65535 in case of error
 */
uint16_t aliro_disambiguation_get_last_distance_data(uint8_t session_idx);

/**
 * aliro_disambiguation_put_pdoa_rssi_data() - Put PDOA and RSSI data to the algo.
 * @pdoa: PDOA in Q4.11 signed format.
 * @rssi: RSSI in Q8.8 signed format.
 * @session_idx: session index.
 * @pdoa_error: whether there is an error in the PDOA measurement.
 * @rssi_error: whether there is an error in the RSSI measurement.
 * @ran_multiplier: The Aliro ranging multiplier used for the session.
 *
 * The ranging multiplier is necessary for timing synchronization between radar and ranging data.
 *
 * Returns:
 *  - 0 on success
 *  - -1 on failure
 */
int aliro_disambiguation_put_pdoa_rssi_data(int16_t pdoa, uint16_t rssi,
					    uint8_t session_idx,
					    bool pdoa_error, bool rssi_error,
					    uint8_t ran_multiplier);

/**
 * struct disambiguation_parameters - Parameters for aliro disambiguation algorithm.
 * @max_cir_threshold: Max absolute CIR to trigger front/back detection.
 * @p_ratio_threshold: Min p_ratio threshold for front detection.
 * @nb_blocks_threshold: Max number of blocks threshold for front detection.
 * @radar_distance: Radar distance to use in user filter, usually 0 or 1.
 * @noise_threshold: Noise threshold for front detection.
 * @shadow_noise_threshold: Noise threshold for side detection.
 * @blind_distance: Distance below which the algorithm starts to fail.
 * @secure_bubble_radius: Secure bubble radius in cm.
 */
struct disambiguation_parameters {
	int max_cir_threshold;
	float p_ratio_threshold;
	int nb_blocks_threshold;
	int radar_distance;
	int noise_threshold;
	int shadow_noise_threshold;
	int blind_distance;
	int secure_bubble_radius;
};

/**
 * struct disambiguation_debug_results - Debug results from aliro disambiguation algorithm.
 * @side: Detection side, 0 for back, 1 for front.
 * @distance_cm: Latest measured distance in centimeters.
 * @mean_pdoa: Mean Phase Difference of Arrival in degrees.
 * @p_ratio: Computed p_ratio which is compared to the p_ratio threshold.
 * @CIR: Max Channel Impulse Response value.
 * @noise_blocks: Number of noise blocks detected.
 */
struct disambiguation_debug_results {
	int side;
	uint16_t distance_cm;
	float mean_pdoa;
	float p_ratio;
	int CIR;
	int noise_blocks;
};

/**
 * aliro_disambiguation() - Run the disambiguation algorithm to determine if the door should open or closed.
 * @session_idx: session index.
 * @params: pointer to the disambiguation input parameters.
 * @results: pointer to the structure to store output debug results.
 *
 * Returns:
 *  - 0 for door closed
 *  - 1 for door open
 *  - -1 in case of error
 */
int aliro_disambiguation(uint8_t session_idx,
			 struct disambiguation_parameters *params,
			 struct disambiguation_debug_results *results);

#ifdef __cplusplus
}
#endif
