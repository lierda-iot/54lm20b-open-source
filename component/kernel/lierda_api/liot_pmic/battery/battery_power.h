#pragma once
#include "battery_gauge.h"

/* Test thresholds for the CY572829 on this DK, not hardware protection limits. */
#define POWER_WARNING_MV 3500U
#define POWER_RECOVERY_MV 3600U
#define POWER_SIMULATE_MV 3250U
#define POWER_DELAY_MS 5000U
#define POWER_FRAME_SIZE 10U

enum power_level { POWER_NORMAL, POWER_LOW, POWER_COUNTDOWN, POWER_SIMULATED, POWER_UNKNOWN };

struct battery_power {
    enum power_level level;
    uint32_t last_ms, start_ms, step_ms;
    uint8_t low_count, recovery_count, done_count, discharge_count, display, remaining;
    bool initialized, usb, warning, simulated, counting;
};

/* All state lives in RAM. No GPIO, PMIC or system power calls. */
void battery_power_update(struct battery_power *p, const struct liot_battery_sample *s,
                          const struct charge_info *c, uint8_t raw, uint32_t now);
void battery_power_frame(uint8_t buf[POWER_FRAME_SIZE], const struct battery_power *p,
                         uint16_t mv, uint8_t raw, uint32_t ms);
