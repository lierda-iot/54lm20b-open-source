#ifndef E_BADGE_POWER_KEY_H
#define E_BADGE_POWER_KEY_H

#include "liot_pmic.h"
#include <stdint.h>

enum e_badge_power_action
{
    E_BADGE_WAIT,
    E_BADGE_SHIP,
    E_BADGE_START,
    E_BADGE_USB_STANDBY,
};

struct e_badge_power_key
{
    bool holding;
    bool wait_release;
    bool wait_removal;
    bool sampled;
    bool power_on;
    bool ship_exit;
    int64_t pressed_ms;
};

/* Both powered states use the same continuous press timer. A completed
 * press cannot trigger another action until K1 has been released. */
static inline bool e_badge_key_held(struct e_badge_power_key *state,
                                  const struct liot_pmic_inputs *inputs, int64_t now_ms)
{
    if (!inputs)
    {
        state->holding = false;
        return false;
    }
    if (!inputs->key_down || inputs->key_released)
    {
        state->wait_release = false;
        state->holding = false;
    }
    if (state->wait_release || !inputs->key_down)
    {
        return false;
    }
    if (!state->holding)
    {
        state->pressed_ms = now_ms;
        state->holding = true;
    }
    if (now_ms - state->pressed_ms < 3000)
    {
        return false;
    }
    state->holding = false;
    state->wait_release = true;
    return true;
}

static inline void e_badge_power_track_vbus(struct e_badge_power_key *state,
                                            const struct liot_pmic_inputs *inputs)
{
    if (inputs->vbus_present)
    {
        state->wait_removal = true;
    }
    else if (inputs->vbus_removed)
    {
        state->wait_removal = false;
    }
}

/* Called after the storage workers are quiet. A held key must not wake
 * the board again when its power rails are cycled. */
static inline enum e_badge_power_action e_badge_shutdown_target(
    struct e_badge_power_key *state, const struct liot_pmic_inputs *inputs)
{
    if (!inputs)
    {
        return E_BADGE_WAIT;
    }
    e_badge_power_track_vbus(state, inputs);
    if (inputs->key_down)
    {
        return E_BADGE_WAIT;
    }
    if (inputs->vbus_present)
    {
        return E_BADGE_USB_STANDBY;
    }
    return state->wait_removal ? E_BADGE_WAIT : E_BADGE_SHIP;
}

/* A null sample is an I2C failure, never evidence of a continuous press. */
static inline enum e_badge_power_action e_badge_power_update(
    struct e_badge_power_key *state, const struct liot_pmic_inputs *inputs, int64_t now_ms)
{
    if (!inputs)
    {
        state->holding = false;
        return E_BADGE_WAIT;
    }
    bool first = !state->sampled;
    state->sampled = true;
    e_badge_power_track_vbus(state, inputs);

    /* Ship exits by either K1 or VBUS. On battery the PMIC already timed
     * the press. A retained reset reason is usable only on the first valid
     * power-on sample, never after USB removal or during a software reset. */
    bool battery_resume = state->power_on && (state->ship_exit || inputs->key_down);
    if (first && !inputs->vbus_present && !inputs->vbus_detected &&
        (inputs->key_wake || battery_resume))
    {
        return E_BADGE_START;
    }
    if (!inputs->key_down)
    {
        state->holding = false;
        state->wait_release = false;
        return state->wait_removal ? E_BADGE_WAIT : E_BADGE_SHIP;
    }

    return e_badge_key_held(state, inputs, now_ms) ? E_BADGE_START : E_BADGE_WAIT;
}

#endif
