#include "battery_power.h"
#include "powerup_config.h"

#define DISPLAY_STEP_MS 30000U
#define MAX_INTERVAL_MS 1500U

/* Display only. The low-voltage policy never consumes SOC. */
static void update_display(struct battery_power *p, const struct liot_battery_sample *s,
                           const struct charge_info *c, uint8_t raw, uint32_t now)
{
    if (raw > 100) {
        p->discharge_count = 0;
        p->done_count = 0;
        if (!p->initialized) p->display = BATTERY_SOC_UNKNOWN;
        return;
    }
    bool charging = s->vbus_present && c->valid && (c->bus & 1U) && c->enabled &&
                    c->reason == READY && !s->charger_error &&
                    (s->state == LIOT_CHARGE_TRICKLE || s->state == LIOT_CHARGE_CC ||
                     s->state == LIOT_CHARGE_CV);
    /* Reserve full for a confirmed normal-voltage termination, not warm derating. */
    bool done = s->vbus_present && c->valid && c->enabled && c->ntc && c->reason == READY &&
                (c->bus & 1U) && !s->charger_error && s->state == LIOT_CHARGE_COMPLETE &&
                (s->charger_status & 0x1eU) == 2U && s->ntc_adc > PROFILE_WARM_ADC &&
                s->ntc_adc < PROFILE_COLD_ADC && s->ntc_reference_ohms == 10000U &&
                c->mv == PROFILE_VTERM_MV && s->voltage_mv + 100U >= c->mv;
    if (!done) p->done_count = 0;
    else if (p->done_count < 3) p->done_count++;

    uint8_t target = raw == 100 ? 99 : raw;
    if (!p->initialized || p->usb != s->vbus_present) {
        if (!p->initialized) p->display = target;
        p->initialized = true;
        p->usb = s->vbus_present;
        p->step_ms = now;
    }
    if (p->done_count == 3) target = 100;
    /* Require consecutive discharge samples during USB supplement mode.
     * An idle charger or fault can lower VBAT purely through relaxation. */
    if (s->vbus_present && c->valid && (c->bus & 1U) &&
        s->state == LIOT_CHARGE_SUPPLEMENT && s->current_valid && s->current_ua > 0) {
        if (p->discharge_count < 5) p->discharge_count++;
    } else {
        p->discharge_count = 0;
    }
    /* Do not show a slow, high estimate during a rapid voltage collapse. */
    if (!s->vbus_present && s->voltage_mv <= POWER_WARNING_MV && p->warning &&
        target < p->display && now - p->step_ms >= 1000U) {
        p->display--;
        p->step_ms = now;
        return;
    }
    if (now - p->step_ms < DISPLAY_STEP_MS) return;
    bool on_battery = !s->vbus_present && c->valid && !(c->bus & 1U);
    if (target > p->display && (charging || done)) {
        p->display++;
    } else if (target < p->display && (on_battery || p->discharge_count == 5)) {
        p->display--;
    } else {
        return;
    }
    p->step_ms = now;
}

static void reset_warning(struct battery_power *p)
{
    p->low_count = 0;
    p->recovery_count = 0;
    p->warning = false;
    p->simulated = false;
    p->counting = false;
}

void battery_power_update(struct battery_power *p, const struct liot_battery_sample *s,
                          const struct charge_info *c, uint8_t raw, uint32_t now)
{
    p->remaining = 0;
    if (!s || !s->voltage_mv || now - p->last_ms > MAX_INTERVAL_MS) {
        /* A gap breaks consecutive evidence. Retain confirmed warnings. */
        p->counting = false;
        p->low_count = p->recovery_count = p->done_count = 0;
        p->discharge_count = 0;
    }
    p->last_ms = now;
    if (!s || !s->voltage_mv) {
        /* Keep the last display value across a missed conversion. */
        if (!p->initialized) p->display = BATTERY_SOC_UNKNOWN;
        if (c->valid && (c->bus & 1U)) reset_warning(p);
        p->level = POWER_UNKNOWN;
        return;
    }
    update_display(p, s, c, raw, now);
    if (s->vbus_present || (c->valid && (c->bus & 1U))) {
        reset_warning(p);
        p->level = POWER_NORMAL;
        return;
    }

    if (s->voltage_mv >= POWER_RECOVERY_MV) {
        if (++p->recovery_count >= 3) reset_warning(p);
    } else {
        p->recovery_count = 0;
    }
    if (s->voltage_mv > POWER_WARNING_MV) {
        p->low_count = 0;
    } else if (!p->warning && ++p->low_count >= 3) {
        p->warning = true;
    }

    if (!p->simulated && s->voltage_mv <= POWER_SIMULATE_MV) {
        p->warning = true;
        if (!p->counting) {
            p->counting = true;
            p->start_ms = now;
        }
        uint32_t elapsed = now - p->start_ms;
        if (elapsed < POWER_DELAY_MS) {
            p->remaining = (POWER_DELAY_MS - elapsed + 999U) / 1000U;
            p->level = POWER_COUNTDOWN;
            return;
        }
        /* Simulation only. Keep the sampling thread, BLE and charger running. */
        p->simulated = true;
    }
    p->counting = false;
    p->level = p->simulated ? POWER_SIMULATED : p->warning ? POWER_LOW : POWER_NORMAL;
}

/* Read-only notification. Match the sample uptime to pair raw and display SOC. */
void battery_power_frame(uint8_t buf[POWER_FRAME_SIZE], const struct battery_power *p,
                         uint16_t mv, uint8_t raw, uint32_t ms)
{
    buf[0] = 1;
    buf[1] = p->level;
    buf[2] = p->remaining;
    buf[3] = raw;
    buf[4] = mv;
    buf[5] = mv >> 8;
    for (unsigned int i = 0; i < 4; i++) buf[6+i] = ms >> (8*i);
}
