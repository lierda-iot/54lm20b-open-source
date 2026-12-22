/* WS 专用供电策略。共用层只提供 nPM1300 寄存器、转换和基础门限。 */
#ifndef BADGE_WS_SUPPLY_H
#define BADGE_WS_SUPPLY_H
#include "badge_pmic.h"

#define WS_CHARGE_TIMEOUT (1U << 5)
#define WS_NTC_STATUS     0x0332
#define WS_NTC_EXTREME    ((1U << 0) | (1U << 3))
#define WS_STABLE_COUNT   5
#define WS_SPREAD_MV      100
#define WS_FALL_MV        50

static inline int ws_check_system(struct measurement *m, bool startup)
{
    if (m->system_mv < (startup ? VSYS_START_MIN : RUN_MIN) || m->system_mv > VSYS_MAX) {
        return reject_supply(m, "VSYS_RANGE", -ERANGE);
    }
    return 0;
}

static inline int ws_check_battery(struct measurement *m, bool startup)
{
    if (m->battery_mv < (startup ? VBAT_START_MIN : RUN_MIN) || m->battery_mv > VBAT_MAX) {
        return reject_supply(m, "VBAT_RANGE", -ERANGE);
    }
    return 0;
}

/* 一旦主电源越界就返回，不等待其他通道。 */
static inline int ws_read_rails(const struct pmic_io *io, struct measurement *m, bool startup)
{
    *m = (struct measurement){.reason = "READ_ADC_MODE"};
    uint8_t mode;
    int err = io->read(ADC_CONFIG, &mode);
    if (err) { return err; }
    if (mode != ADC_SINGLE_MODE) { return reject_supply(m, "ADC_MODE_CONFLICT", -EBUSY); }
    m->reason = "READ_VSYS";
    err = measure_channel(io, &s_vsys, &m->system_mv);
    if (err) { return err; }
    err = ws_check_system(m, startup);
    if (err) { return err; }
    m->reason = "READ_VBAT";
    err = measure_channel(io, &s_vbat, &m->battery_mv);
    return err ? err : ws_check_battery(m, startup);
}

static inline int ws_check_health(struct measurement *m)
{
    /* 仅单独的锁存充电超时允许复核，传感器、低电压和混合故障均拦截。 */
    if (m->error & ~WS_CHARGE_TIMEOUT) { return reject_supply(m, "CHARGER_FAULT", -EIO); }
    if (m->charge & CHARGE_OVERHEAT) { return reject_supply(m, "CHARGE_OVERHEAT", -EIO); }
    if (m->die_mc < DIE_MIN_MC || m->stop_mc < DIE_MIN_MC || m->stop_mc > DIE_MAX_MC ||
        (m->die & ~1U)) {
        return reject_supply(m, "INVALID_DIE_TEMP_OR_LIMIT", -EIO);
    }
    if (m->die_mc >= m->stop_mc || m->die_mc >= DIE_STOP_MC) {
        return reject_supply(m, "DIE_OVERHEAT", -ERANGE);
    }
    return 0;
}

static inline int ws_assess_supply(struct measurement *m, bool startup)
{
    int err = ws_check_system(m, startup);
    if (!err) { err = ws_check_battery(m, startup); }
    if (!err) { err = ws_check_health(m); }
    if (err) { return err; }

    const bool present = (m->vbus & VBUS_PRESENT) != 0;
    const bool over = (m->vbus & VBUS_OVERVOLT) != 0;
    const bool under = (m->vbus & VBUS_UNDERVOLT) != 0;
    const bool weak = m->vbus_mv < USB_MIN_MV;
    if (m->vbus_mv >= USB_OVP_MV || (present && over && !under)) {
        return reject_supply(m, "VBUS_OVERVOLTAGE", -ERANGE);
    }
    if (m->die & 1U) { return reject_supply(m, "TEMP_CONFLICT", -EAGAIN); }
    /* 缺席时按输入是否可用判断，不要求零点精确，也不把 0x0C 当成有效过压证据。
     * 在场且欠压标志与测量相符时，依据主电源复核结果继续工作。 */
    if ((!present && (!weak || (m->vbus & VBUS_OUT_ACTIVE) || (over && !under))) ||
        (present && (over || under != weak))) {
        return reject_supply(m, "VBUS_CONFLICT", -EAGAIN);
    }
    m->reason = present && weak ? "USB_WEAK" :
                m->error ? "CHARGE_TIMEOUT_RECHECKED" : "OK";
    return 0;
}

/* 快速轮只读关键电压。完整轮在关键电压合格后才做温度和输入诊断。 */
static inline int ws_sample_supply(const struct pmic_io *io, struct measurement *m, bool startup)
{
    int err = ws_read_rails(io, m, startup);
    if (err) { return err; }
    uint8_t msb, lsb;
    m->reason = "READ_DIE_TEMP";
    err = measure_channel(io, &s_temp, &m->die_mc);
    if (err) { return err; }
    m->reason = "READ_TEMP_LIMIT";
    err = io->read(DIE_STOP_MSB, &msb);
    if (!err) { err = io->read(DIE_STOP_LSB, &lsb); }
    if (err) { return err; }
    m->stop_mc = die_temperature_mc((msb << ADC_LOW_BITS) | (lsb & ADC_LOW_MASK));
    m->reason = "READ_PMIC_STATUS";
    err = io->read(DIE_STATUS, &m->die);
    if (!err) { err = io->read(CHARGE_STATUS, &m->charge); }
    if (!err) { err = io->read(CHARGE_ERROR, &m->error); }
    if (err) { return err; }
    err = ws_check_health(m);
    if (err) { return err; }
    if (m->error == WS_CHARGE_TIMEOUT) {
        uint8_t ntc;
        m->reason = "READ_NTC_STATUS";
        err = io->read(WS_NTC_STATUS, &ntc);
        if (err) { return err; }
        if (ntc & WS_NTC_EXTREME) { return reject_supply(m, "NTC_EXTREME", -EIO); }
    }
    m->reason = "READ_VBUS";
    err = measure_channel(io, &s_usb, &m->vbus_mv);
    if (err) { return err; }
    m->reason = "READ_VBUS_STATUS";
    err = io->read(VBUS_STATUS, &m->vbus);
    if (err) { return err; }
    m->complete = true;
    return ws_assess_supply(m, startup);
}

struct ws_voltage_window {
    int min, max, first, last;
    unsigned int falls;
    bool rose;
};

enum ws_window_step { WS_COLLECT, WS_SETTLE, WS_FALLING, WS_READY };

static inline enum ws_window_step ws_track_voltage(struct ws_voltage_window *v,
                                                    int mv, unsigned int count)
{
    if (!count) {
        *v = (struct ws_voltage_window){.min = mv, .max = mv, .first = mv, .last = mv};
        return WS_COLLECT;
    }
    if (v->max - mv > WS_SPREAD_MV) { return WS_FALLING; }
    if (mv - v->min > WS_SPREAD_MV) { return WS_SETTLE; }
    if (mv < v->last) { ++v->falls; }
    if (mv > v->last) { v->rose = true; }
    v->last = mv;
    if (mv < v->min) { v->min = mv; }
    if (mv > v->max) { v->max = mv; }
    if (count + 1 < WS_STABLE_COUNT) { return WS_COLLECT; }
    return !v->rose && v->falls >= 3 && v->first - mv >= WS_FALL_MV ? WS_FALLING : WS_READY;
}
#endif
