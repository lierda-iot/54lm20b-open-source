#include "battery_gauge.h"

#ifdef CONFIG_NRF_FUEL_GAUGE
#include <math.h>
#include <nrf_fuel_gauge.h>
#include "powerup_config.h"

static const struct battery_model model = {
#include "CY572829-1S1P.inc"
};

static struct {
    bool running, usb;
    uint32_t ms;
    uint16_t ma;
    uint8_t iterm_pct;
    enum nrf_fuel_gauge_charge_state state;
} gauge;

static enum nrf_fuel_gauge_charge_state phase(const struct liot_battery_sample *s,
                                               const struct charge_info *c)
{
    if (!s->vbus_present || !c->enabled || c->reason != READY || s->charger_error) {
        return NRF_FUEL_GAUGE_CHARGE_STATE_IDLE;
    }
    switch (s->state) {
    case LIOT_CHARGE_TRICKLE:
        return NRF_FUEL_GAUGE_CHARGE_STATE_TRICKLE;
    case LIOT_CHARGE_CC:
        return (s->vbus_status & 2U) || s->ntc_adc >= PROFILE_COOL_ADC ?
            NRF_FUEL_GAUGE_CHARGE_STATE_CC_LIMITED : NRF_FUEL_GAUGE_CHARGE_STATE_CC;
    case LIOT_CHARGE_CV:
        return NRF_FUEL_GAUGE_CHARGE_STATE_CV;
    case LIOT_CHARGE_COMPLETE:
        /* Ignore conflicting phase bits, never infer full from voltage. */
        if ((s->charger_status & 0x1eU) == 2U) {
            return NRF_FUEL_GAUGE_CHARGE_STATE_COMPLETE;
        }
        break;
    default:
        break;
    }
    return NRF_FUEL_GAUGE_CHARGE_STATE_IDLE;
}

static bool inform(const struct liot_battery_sample *s, const struct charge_info *c)
{
    union nrf_fuel_gauge_ext_state_info_data data;
    if (!gauge.running || gauge.ma != c->ma || gauge.iterm_pct != c->iterm_pct) {
        data.charge_current_limit = c->ma / 1000.f;
        if (nrf_fuel_gauge_ext_state_update(NRF_FUEL_GAUGE_EXT_STATE_INFO_CHARGE_CURRENT_LIMIT,
                                            &data)) return false;
        data.charge_term_current = c->ma * c->iterm_pct / 100000.f;
        if (nrf_fuel_gauge_ext_state_update(NRF_FUEL_GAUGE_EXT_STATE_INFO_TERM_CURRENT,
                                            &data)) return false;
        gauge.ma = c->ma;
        gauge.iterm_pct = c->iterm_pct;
    }
    if (!gauge.running || gauge.usb != s->vbus_present) {
        if (nrf_fuel_gauge_ext_state_update(s->vbus_present ?
                NRF_FUEL_GAUGE_EXT_STATE_INFO_VBUS_CONNECTED :
                NRF_FUEL_GAUGE_EXT_STATE_INFO_VBUS_DISCONNECTED, NULL)) return false;
        gauge.usb = s->vbus_present;
    }
    data.charge_state = phase(s, c);
    if (!gauge.running || gauge.state != data.charge_state) {
        if (nrf_fuel_gauge_ext_state_update(NRF_FUEL_GAUGE_EXT_STATE_INFO_CHARGE_STATE_CHANGE,
                                            &data)) return false;
        gauge.state = data.charge_state;
    }
    return true;
}

static enum soc_source update(const struct liot_battery_sample *s, const struct charge_info *c,
                              uint32_t ms, uint8_t *percent)
{
    if (!s || !s->voltage_mv || !s->current_valid || s->ntc_reference_ohms != 10000 ||
        !s->ntc_adc || s->ntc_adc >= 1023 || !c->valid || !c->ntc || !c->ma ||
        (c->iterm_pct != 10 && c->iterm_pct != 20) ||
        s->vbus_present != !!(c->bus & 1U)) {
        return SOC_CURVE_INPUT;
    }
    float v = s->voltage_mv / 1000.f;
    /* liot_pmic already uses the Nordic sign convention (negative on charge). */
    float i = s->current_ua / 1000000.f;
    float t = 1.f / (1.f / 298.15f - logf(1024.f / s->ntc_adc - 1.f) / 3435.f) - 273.15f;
    if (!isfinite(t)) return SOC_CURVE_INPUT;

    uint32_t dt = ms - gauge.ms;
    /* Don't integrate one reading across an unobserved interval. */
    if (!gauge.running || dt > 2500U) {
        gauge.running = false;
        struct nrf_fuel_gauge_init_parameters p =
            NRF_FUEL_GAUGE_DEFAULT_INIT_PARAMETERS_SECONDARY(v, i, t, &model);
        if (nrf_fuel_gauge_init(&p, NULL) || !inform(s, c)) return SOC_CURVE_ERROR;
        gauge.running = true;
        gauge.ms = ms;
        return SOC_CURVE_INPUT; /* First prediction needs a second sample. */
    }
    if (!dt) return SOC_CURVE_INPUT;
    float soc = NAN;
    if (!inform(s, c) || nrf_fuel_gauge_process(v, i, t, dt / 1000.f, &soc, NULL) ||
        !isfinite(soc) || soc < 0.f || soc > 100.f) {
        gauge.running = false;
        return SOC_CURVE_ERROR;
    }
    gauge.ms = ms;
    *percent = (uint8_t)(soc + 0.5f);
    return SOC_NORDIC;
}
#endif

struct battery_soc gauge_sample(const struct liot_battery_sample *s,
                                const struct charge_info *c, uint32_t ms)
{
    static uint32_t filtered_uv;
    struct battery_soc result = {
        .percent = battery_soc_estimate(&filtered_uv, s ? s->voltage_mv : 0),
        .source = SOC_CURVE,
    };
#ifdef CONFIG_NRF_FUEL_GAUGE
    result.source = update(s, c, ms, &result.percent);
#else
    (void)c;
    (void)ms;
#endif
    return result;
}
