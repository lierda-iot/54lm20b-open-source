/* CY572829-1S1P only. Called by the sampling thread between conversions. */
#include "charger.h"
#include "powerup_config.h"
#include "liot_pmic_port.h"
#include <errno.h>

enum { BCH = 3, EN = 4, CLR = 5, DIS = 6, DIS_CLR = 7, ISET = 8,
       TERM = 12, TRICKLE = 14, ITERM = 15, COLD = 16, LOW_CHARGE = 0x50,
       ADC = 5, NTC_SEL = 10, AUTO_UPDATE = 12,
       VBUS = 2, ILIM_UPDATE = 0, ILIM = 1, ILIM_STARTUP = 2, BUS_STATUS = 7 };

/* nPM1300 BCHGVTERM codes 4..13 cover 4000..4450 mV in 50 mV steps.
 * Limit the setpoint to 4350 mV for margin below the 4400 mV pack limit. */
enum {
    MAX_VTERM_MV = 4350,
    VTERM_MV = PROFILE_VTERM_MV,
    VTERM_CODE = 4 + (VTERM_MV - 4000) / 50,
    VTERM_WARM_CODE = 4 + (PROFILE_WARM_MV - 4000) / 50,
    ILIM_CODE = PROFILE_VBUS_MA / 100,
};
_Static_assert(VTERM_MV >= 4000 && VTERM_MV <= MAX_VTERM_MV && VTERM_MV % 50 == 0,
               "Unsupported CY572829 charge voltage");

static int checked(uint8_t base, uint8_t reg, uint8_t val)
{
    uint8_t actual;
    if (liot_pmic_port_write(base, reg, val) ||
        liot_pmic_port_read(base, reg, &actual) || actual != val) {
        return -EIO;
    }
    return 0;
}

int charge_stop(void)
{
    uint8_t en;
    if (liot_pmic_port_write(BCH, CLR, 1) ||
        liot_pmic_port_read(BCH, EN, &en) || (en & 1)) {
        return -EIO;
    }
    return 0;
}

bool charge_allowed_ma(uint16_t ma)
{
    return ma == 100 || ma == 140 || ma == 200 || ma == 350;
}

/* Consecutive MSB/LSB pairs from NTCCOLD through DIETEMPRESUME. */
static const uint16_t thresholds[] = {
    PROFILE_COLD_ADC, PROFILE_COOL_ADC, PROFILE_WARM_ADC, PROFILE_HOT_ADC,
    PROFILE_DIE_STOP_ADC, PROFILE_DIE_RESUME_ADC,
};

int charge_prepare(uint16_t ma)
{
    if (!charge_allowed_ma(ma)) {
        return -EINVAL;
    }
    uint8_t flags;
    if (charge_stop() || liot_pmic_port_write(BCH, CLR, 2) ||
        liot_pmic_port_write(BCH, DIS_CLR, 3) ||
        liot_pmic_port_read(BCH, DIS, &flags) || (flags & 3) ||
        checked(ADC, NTC_SEL, 1) || checked(BCH, LOW_CHARGE, 0) ||
        checked(BCH, ISET, ma / 4) || checked(BCH, ISET + 1, (ma / 2) & 1) ||
        checked(BCH, TRICKLE, 0) || /* 2.9 V, validated by the importer */
        checked(BCH, ITERM, PROFILE_ITERM_PERCENT == 20) ||
        checked(BCH, TERM, VTERM_CODE) || checked(BCH, TERM + 1, VTERM_WARM_CODE)) {
        return -EIO;
    }
    for (size_t i = 0; i < sizeof(thresholds) / sizeof(thresholds[0]); i++) {
        if (checked(BCH, COLD + 2*i, thresholds[i] >> 2) ||
            checked(BCH, COLD + 2*i + 1, thresholds[i] & 3)) {
            return -EIO;
        }
    }
    /* Never override the discharge range. A zero profile limit preserves
     * both the existing live and startup VBUS settings. */
    if (liot_pmic_port_write(ADC, AUTO_UPDATE, 1)) return -EIO;
#if PROFILE_VBUS_MA != 0
    if (checked(VBUS, ILIM_STARTUP, ILIM_CODE) || checked(VBUS, ILIM, ILIM_CODE) ||
        liot_pmic_port_write(VBUS, ILIM_UPDATE, 1)) {
        return -EIO;
    }
#endif
    return 0;
}

static int snapshot(struct charge_info *c)
{
    uint8_t en, dis, current[2], v, warm, iterm, sel;
    if (liot_pmic_port_read(BCH, EN, &en) ||
        liot_pmic_port_read(BCH, DIS, &dis) ||
        liot_pmic_port_read_burst(BCH, ISET, current, 2) ||
        liot_pmic_port_read(BCH, TERM, &v) ||
        liot_pmic_port_read(BCH, TERM + 1, &warm) ||
        liot_pmic_port_read(BCH, ITERM, &iterm) ||
        liot_pmic_port_read(VBUS, ILIM, &c->ilim_code) ||
        liot_pmic_port_read(ADC, NTC_SEL, &sel) ||
        liot_pmic_port_read(VBUS, BUS_STATUS, &c->bus) || v > 13 || warm > 13 || iterm > 1) {
        return -EIO;
    }
    c->enabled = en & 1;
    c->ntc = !(dis & 2) && sel == 1;
    c->recharge = !(dis & 1);
    c->ma = current[0] * 4 + (current[1] & 1) * 2;
    c->mv = (v < 4 ? 3500 : 3800) + 50 * v;
    c->warm_mv = (warm < 4 ? 3500 : 3800) + 50 * warm;
    c->iterm_pct = iterm ? 20 : 10;
    c->valid = true;
    return 0;
}

struct charge_info charge_observe(void)
{
    struct charge_info c = {0};
    if (snapshot(&c)) c.reason = IO_ERROR;
    return c;
}

static enum charge_reason guard(const struct liot_battery_sample *s,
                                const struct charge_info *c)
{
    if (!s) return NO_SAMPLE;
    if (s->charger_error || (s->charger_status & 0x40)) return PROTECTION;
    if (!s->vbus_present || !(c->bus & 1)) return NO_USB;
    if (c->bus & 0x1c) return PROTECTION;
    if (s->ntc_reference_ohms != 10000 || !s->ntc_adc || s->ntc_adc >= 1023) return BAD_NTC;
    if (s->ntc_adc >= PROFILE_COLD_ADC || s->ntc_adc <= PROFILE_HOT_ADC) return TEMPERATURE;
    return READY;
}

struct charge_info charge_update(const struct liot_battery_sample *s, bool start,
                                 uint16_t ma)
{
    struct charge_info c = {0};
    if (snapshot(&c)) goto error;
    c.reason = guard(s, &c);
    if (c.reason) {
        if (c.enabled && (charge_stop() || snapshot(&c))) goto error;
        return c;
    }
    if (!start) return c;
    if (!charge_allowed_ma(ma) || charge_prepare(ma) || snapshot(&c) ||
        !c.ntc || !c.recharge || c.ma != ma || c.mv != VTERM_MV ||
        c.warm_mv != PROFILE_WARM_MV || c.iterm_pct != PROFILE_ITERM_PERCENT ||
        !(c.bus & 1) || (c.bus & 0x1c) ||
        liot_pmic_port_write(BCH, EN, 1) || snapshot(&c) || !c.enabled) goto error;
    /* Acknowledge charger events only, without clearing fault reasons. */
    if (liot_pmic_port_write(0, 7, 0x3f)) goto error;
    return c;
error:
    charge_stop();
    c.valid = false;
    c.reason = IO_ERROR;
    return c;
}

int charge_init(struct charge_policy *p)
{
    *p = (struct charge_policy){0};
    if (charge_prepare(PROFILE_DEFAULT_MA)) {
        p->fault = IO_ERROR;
        return -EIO;
    }
    p->target = PROFILE_DEFAULT_MA;
    p->pending = true;
    return 0;
}

struct charge_info charge_step(struct charge_policy *p,
                               const struct liot_battery_sample *s,
                               int request, bool authorized)
{
    bool apply = authorized && request > 0 && request <= 350 && charge_allowed_ma(request);
    if (request == 0) {
        p->manual_stop = true;
        p->pending = false;
        if (charge_stop()) p->fault = IO_ERROR;
    }
    uint16_t desired = apply ? request : p->target;
    bool auto_start = p->pending && !p->manual_stop && !p->fault;
    struct charge_info c = charge_update(s, apply || auto_start, desired);
    if (!c.valid) {
        p->fault = IO_ERROR;
    } else if (c.reason && c.reason != NO_USB) {
        if (!p->fault) p->fault = c.reason;
    } else if (c.enabled) {
        if (!desired || c.ma != desired || c.mv != VTERM_MV || !c.ntc || !c.recharge ||
            c.warm_mv != PROFILE_WARM_MV || c.iterm_pct != PROFILE_ITERM_PERCENT) {
            p->fault = PROFILE_CHANGED;
            c.reason = PROFILE_CHANGED;
        } else if (apply) {
            p->fault = READY;
            p->manual_stop = false;
            p->target = desired;
        }
        p->pending = false;
    } else if (c.reason == NO_USB && p->target && !p->manual_stop && !p->fault) {
        p->pending = true;
    }
    /* Keep the live guard separate from the latch: after recovery BUTTON1
     * may authorize a new start. A USB cycle alone cannot clear the latch. */
    if (p->fault || p->manual_stop) {
        p->pending = false;
        if (c.enabled) {
            if (charge_stop()) {
                c.valid = false;
                c.reason = p->fault = IO_ERROR;
            } else {
                c.enabled = false;
            }
        }
    }
    return c;
}
