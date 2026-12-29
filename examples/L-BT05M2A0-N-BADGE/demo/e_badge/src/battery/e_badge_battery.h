#pragma once

#include "battery_power.h"

struct e_badge_battery_view {
    int32_t current_ua;
    bool current_valid;
    uint16_t mv;
    uint8_t percent, mode, seconds, error;
    enum power_level level;
};

void e_badge_battery_start(void);
void e_badge_battery_stop(void);
/* System workqueue only. Don't start another ADC task between start and read. */
bool e_badge_battery_adc_busy(void);
bool e_badge_battery_next(struct e_badge_battery_view *out);
