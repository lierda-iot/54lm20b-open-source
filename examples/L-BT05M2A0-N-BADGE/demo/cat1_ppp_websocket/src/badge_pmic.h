/* nPM1300 PS v1.3 第 6.1、6.2、7.1、7.7 节。地址高字节为模块号。 */
#ifndef BADGE_PMIC_H
#define BADGE_PMIC_H

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

/* WS 终端使用 ASCII，独立电源自检保留现有中文说明。 */
#ifdef CONFIG_BADGE_MODEM_POWER_CONTROL
#define PMIC_REASON(code, description) code
#else
#define PMIC_REASON(code, description) description
#endif

#define VBUS_PRESENT       (1U << 0)
#define VBUS_OVERVOLT      (1U << 2)
#define VBUS_UNDERVOLT     (1U << 3)
#define VBUS_OUT_ACTIVE    (1U << 5)
#define CHARGE_OVERHEAT    (1U << 6)

/* 单节电池工程窗口，单位 mV。 */
#define VBAT_START_MIN     3600
#define VSYS_START_MIN     3500
#define RUN_MIN            3400
#define VBAT_MAX           4250
#define VSYS_MAX           5350
#define USB_MIN_MV         3600
#define USB_OVP_MV         5500
#define DIE_MIN_MC         (-40000)
#define DIE_STOP_MC        110000
#define MAX_RECHECKS       2

struct measurement {
    int battery_mv;
    int system_mv;
    int vbus_mv;
    int die_mc;
    int stop_mc;
    uint8_t vbus;
    uint8_t die;
    uint8_t charge;
    uint8_t error;
    const char *reason;
    bool complete;
};

#define DIE_MAX_MC 125000

/* nRF Connect SDK npm13xx_charger.c 的芯片结温公式，单位为千分之一摄氏度。 */
static inline int die_temperature_mc(const int code)
{
    return 394670 - (code * 3963) / 5;
}

static inline int reject_supply(struct measurement *const m, const char *const why,
                                const int err)
{
    m->reason = why;
    return err;
}

static inline int assess_supply(struct measurement *const m, const bool startup)
{
    if (!m) { return -EINVAL; }
    const bool present = (m->vbus & VBUS_PRESENT) != 0U;
    const bool over = (m->vbus & VBUS_OVERVOLT) != 0U;
    const bool under = (m->vbus & VBUS_UNDERVOLT) != 0U;
    const bool high = (m->die & 1U) != 0U;
    if (m->battery_mv < (startup ? VBAT_START_MIN : RUN_MIN) || m->battery_mv > VBAT_MAX) {
        return reject_supply(m, PMIC_REASON("VBAT_RANGE", "VBAT越界"), -ERANGE);
    }
    if (m->system_mv < (startup ? VSYS_START_MIN : RUN_MIN) || m->system_mv > VSYS_MAX) {
        return reject_supply(m, PMIC_REASON("VSYS_RANGE", "VSYS越界"), -ERANGE);
    }
    if (m->error) { return reject_supply(m, PMIC_REASON("CHARGER_FAULT", "充电故障"), -EIO); }
    if (m->charge & CHARGE_OVERHEAT) { return reject_supply(m, PMIC_REASON("CHARGE_OVERHEAT", "过热暂停充电"), -EIO); }
    if (m->die_mc < DIE_MIN_MC || m->stop_mc < DIE_MIN_MC || m->stop_mc > DIE_MAX_MC ||
        (m->die & ~1U)) {
        return reject_supply(m, PMIC_REASON("INVALID_DIE_TEMP_OR_LIMIT", "芯片温度或门限无效"), -EIO);
    }
    if (m->die_mc >= m->stop_mc || m->die_mc >= DIE_STOP_MC) {
        return reject_supply(m, PMIC_REASON("DIE_OVERHEAT", "芯片温度达到关断门限"), -ERANGE);
    }
    if (m->vbus_mv >= USB_OVP_MV) { return reject_supply(m, PMIC_REASON("VBUS_OVERVOLTAGE", "VBUS实测过压"), -ERANGE); }
    if (present && m->vbus_mv < USB_MIN_MV) {
        return reject_supply(m, PMIC_REASON("VBUS_UNDERVOLTAGE", "VBUS在场但实测欠压"), -ERANGE);
    }
    /* 纯电池实测 VBUS 为零时，允许仅过压和欠压两位置位（0x0C）。 */
    const bool battery_only = m->vbus_mv == 0 &&
                              m->vbus == (VBUS_OVERVOLT | VBUS_UNDERVOLT);
    const bool conflict = present ? (over || under) :
        ((over && !battery_only) || (m->vbus & VBUS_OUT_ACTIVE) || m->vbus_mv >= USB_MIN_MV);
    if (high && conflict) { return reject_supply(m, PMIC_REASON("TEMP_VBUS_CONFLICT", "温度及VBUS状态矛盾"), -EAGAIN); }
    if (high) { return reject_supply(m, PMIC_REASON("TEMP_CONFLICT", "芯片测温与过热标志矛盾"), -EAGAIN); }
    if (conflict) { return reject_supply(m, PMIC_REASON("VBUS_CONFLICT", "VBUS实测与状态矛盾"), -EAGAIN); }
    m->reason = PMIC_REASON("OK", "正常");
    return 0;
}

#define ADC_EVENTS         0x0002
#define ADC_EVENTS_CLEAR   0x0003
#define VBUS_STATUS        0x0207
#define DIE_STOP_MSB       0x0318
#define DIE_STOP_LSB       0x0319
#define DIE_STATUS         0x0333
#define CHARGE_STATUS      0x0334
#define CHARGE_ERROR       0x0336
#define ADC_CONFIG         0x0509
#define ADC_SINGLE_MODE    0
#define ADC_TIMEOUT_MS     20
#define ADC_TRIGGER        1
#define ADC_STEPS          1024
#define ADC_LOW_MASK       3U
#define ADC_LOW_BITS       2

struct pmic_io {
    int (*read)(uint16_t reg, uint8_t *value);
    int (*write)(uint16_t reg, uint8_t value);
    int64_t (*now)(void);
    void (*wait)(void);
};

struct adc_channel {
    uint16_t task;
    uint8_t ready;
    uint16_t msb;
    uint16_t lsb;
    uint8_t shift;
    int full_scale_mv;
};

static const struct adc_channel s_vbat = {0x0500, 1U << 0, 0x0511, 0x0515, 0, 5000};
static const struct adc_channel s_vsys = {0x0503, 1U << 3, 0x0514, 0x0515, 6, 6375};
static const struct adc_channel s_temp = {0x0502, 1U << 2, 0x0513, 0x0515, 4, 0};
/* VBUS 复用 VBAT3 结果，低两位位于 GP1，不能使用 GP0。 */
static const struct adc_channel s_usb = {0x0507, 1U << 7, 0x0519, 0x051a, 6, 7500};

static inline int measure_channel(const struct pmic_io *const io,
                                  const struct adc_channel *const ch, int *const result)
{
    uint8_t flags = 0, msb = 0, lsb = 0;
    int err = io->write(ADC_EVENTS_CLEAR, ch->ready);
    if (!err) { err = io->write(ch->task, ADC_TRIGGER); }
    if (err) { return err; }
    const int64_t deadline = io->now() + ADC_TIMEOUT_MS;
    for (;;) {
        err = io->read(ADC_EVENTS, &flags);
        if (err) { return err; }
        if (io->now() >= deadline) { return -ETIMEDOUT; }
        if (flags & ch->ready) { break; }
        io->wait();
    }
    err = io->read(ch->msb, &msb);
    if (!err) { err = io->read(ch->lsb, &lsb); }
    if (err) { return err; }
    const int raw = (msb << ADC_LOW_BITS) | ((lsb >> ch->shift) & ADC_LOW_MASK);
    *result = ch->full_scale_mv ? (raw * ch->full_scale_mv + ADC_STEPS / 2) / ADC_STEPS
                                : die_temperature_mc(raw);
    return 0;
}

static inline int sample_supply(const struct pmic_io *const io, struct measurement *const m,
                                const bool startup)
{
    if (!m || !io || !io->read || !io->write || !io->now || !io->wait) { return -EINVAL; }
    *m = (struct measurement){.reason = PMIC_REASON("READ_ADC_MODE", "读取ADC模式")};
    uint8_t mode = 0, msb = 0, lsb = 0;
    int err = io->read(ADC_CONFIG, &mode);
    if (err) { return err; }
    if (mode != ADC_SINGLE_MODE) { return reject_supply(m, PMIC_REASON("ADC_MODE_CONFLICT", "ADC模式冲突"), -EBUSY); }
    m->reason = PMIC_REASON("READ_VBAT", "测量VBAT");
    err = measure_channel(io, &s_vbat, &m->battery_mv);
    if (err) { return err; }
    m->reason = PMIC_REASON("READ_VSYS", "测量VSYS");
    err = measure_channel(io, &s_vsys, &m->system_mv);
    if (err) { return err; }
    m->reason = PMIC_REASON("READ_DIE_TEMP", "测量芯片温度");
    err = measure_channel(io, &s_temp, &m->die_mc);
    if (err) { return err; }
    m->reason = PMIC_REASON("READ_VBUS", "测量VBUS");
    err = measure_channel(io, &s_usb, &m->vbus_mv);
    if (err) { return err; }
    m->reason = PMIC_REASON("READ_TEMP_LIMIT", "读取温度门限");
    err = io->read(DIE_STOP_MSB, &msb);
    if (!err) { err = io->read(DIE_STOP_LSB, &lsb); }
    if (err) { return err; }
    m->stop_mc = die_temperature_mc((msb << ADC_LOW_BITS) | (lsb & ADC_LOW_MASK));
    m->reason = PMIC_REASON("READ_PMIC_STATUS", "读取PMIC状态");
    err = io->read(VBUS_STATUS, &m->vbus);
    if (!err) { err = io->read(DIE_STATUS, &m->die); }
    if (!err) { err = io->read(CHARGE_STATUS, &m->charge); }
    if (!err) { err = io->read(CHARGE_ERROR, &m->error); }
    if (err) { return err; }
    m->complete = true;
    return assess_supply(m, startup);
}

/* 总线可自行返回 -EAGAIN，只有完整采样后的状态矛盾才允许复测。 */
static inline bool should_recheck(const struct measurement *const m, const int err,
                                  const unsigned int retries)
{
    return m && m->complete && err == -EAGAIN && retries < MAX_RECHECKS;
}
#endif
