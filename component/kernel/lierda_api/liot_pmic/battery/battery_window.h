#pragma once

#include "liot_pmic.h"
#include <stddef.h>

#define WINDOW_SAMPLES 10U

struct battery_report {
    struct liot_battery_sample last;
    uint8_t voltages;
    uint8_t currents;
};

/* One slot per second. Only the latest successful sample needs metadata. */
struct battery_reading {
    int32_t current_ua;
    uint16_t voltage_mv;
    bool voltage_valid;
    bool current_valid;
};

struct battery_window {
    struct battery_reading readings[WINDOW_SAMPLES];
    struct liot_battery_sample last;
    uint8_t ticks;
};

static inline bool battery_window_push(struct battery_window *w,
                                       const struct liot_battery_sample *s,
                                       struct battery_report *out)
{
    /* Failed conversions occupy their slot without biasing either average. */
    w->readings[w->ticks++] = (struct battery_reading){
        .voltage_mv = s ? s->voltage_mv : 0,
        .current_ua = s && s->current_valid ? s->current_ua : 0,
        .voltage_valid = s != NULL,
        .current_valid = s && s->current_valid,
    };
    if (s) {
        w->last = *s;
    }
    if (w->ticks < WINDOW_SAMPLES) {
        return false;
    }

    uint32_t sum_mv = 0;
    int32_t sum_ua = 0; /* At most 10 * 1120000 uA. */
    *out = (struct battery_report){.voltages = 0};
    for (unsigned int i = 0; i < WINDOW_SAMPLES; ++i) {
        const struct battery_reading *r = &w->readings[i];
        if (r->voltage_valid) {
            sum_mv += r->voltage_mv;
            out->voltages++;
        }
        if (r->current_valid) {
            sum_ua += r->current_ua;
            out->currents++;
        }
    }
    if (out->voltages) {
        out->last = w->last;
        out->last.voltage_mv = (sum_mv + out->voltages / 2) / out->voltages;
    }
    out->last.current_valid = out->currents != 0;
    if (out->currents) {
        int32_t half = out->currents / 2;
        out->last.current_ua = (sum_ua + (sum_ua < 0 ? -half : half)) / out->currents;
    } else {
        out->last.current_ua = 0;
    }
    /* The next block overwrites all ten slots before they are read again. */
    w->ticks = 0;
    return true;
}
