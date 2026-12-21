#pragma once

#include "charger.h"
#include "battery_soc.h"

/* Wire values in bits 6..7 of the flags byte. Zero keeps the v3 frame. */
enum soc_source {
    SOC_CURVE = 0, SOC_NORDIC = 1, SOC_CURVE_INPUT = 2, SOC_CURVE_ERROR = 3
};

struct battery_soc {
    uint8_t percent;
    enum soc_source source;
};

/* One battery, one sampling thread. No PMIC writes or persistent state. */
struct battery_soc gauge_sample(const struct liot_battery_sample *s,
                                const struct charge_info *c, uint32_t ms);
