#pragma once

#include <stdint.h>

#define BATTERY_SOC_UNKNOWN UINT8_MAX

/* Approximate display curve for the 3.85 V / 4.40 V pack used on e_badge.
 * 0..100% in 10% increments. Never use for charge or cutoff control. */
static inline uint8_t battery_soc_estimate(uint32_t *filtered_uv, uint16_t mv)
{
    static const uint16_t curve_mv[] = {
        3000, 3421, 3647, 3724, 3807, 3877, 3955, 4039, 4117, 4211, 4400
    };
    if (!mv) {
        *filtered_uv = 0;
        return BATTERY_SOC_UNKNOWN;
    }

    uint32_t uv = mv * 1000U;
    if (*filtered_uv) {
        uv = (*filtered_uv * 3U + uv) / 4U;
    }
    *filtered_uv = uv;
    if (uv <= curve_mv[0] * 1000U) {
        return 0;
    }
    for (unsigned int i = 1; i < sizeof(curve_mv) / sizeof(curve_mv[0]); ++i) {
        uint32_t high = curve_mv[i] * 1000U;
        if (uv <= high) {
            uint32_t low = curve_mv[i - 1] * 1000U;
            uint32_t span = high - low;
            return (i - 1) * 10U + ((uv - low) * 10U + span / 2U) / span;
        }
    }
    return 100;
}
