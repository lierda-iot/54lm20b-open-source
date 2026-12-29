/* From cat1_ppp_websocket ac2cfe7. Single-shot ADC helpers only. */
/* nPM1300 PS v1.3 第 6.1、6.2、7.1、7.7 节。地址高字节为模块号。 */
#ifndef BADGE_PMIC_H
#define BADGE_PMIC_H

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#define VBUS_PRESENT       (1U << 0)
#define VBUS_OVERVOLT      (1U << 2)
#define VBUS_UNDERVOLT     (1U << 3)
#define VBUS_OUT_ACTIVE    (1U << 5)
#define CHARGE_OVERHEAT    (1U << 6)

/* CAT1 admission limits on the PMIC battery reading (mV), not charge
 * setpoints. U12 regulates VSYS to VOUT_3V8; TP14 isn't sampled here. */
#define CAT1_VBAT_MIN      3300
#define CAT1_VBAT_MAX      4500
#define VSYS_START_MIN     3500
#define VSYS_RUN_MIN       3400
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

/* 总线可自行返回 -EAGAIN，只有完整采样后的状态矛盾才允许复测。 */
static inline bool should_recheck(const struct measurement *const m, const int err,
                                  const unsigned int retries)
{
    return m && m->complete && err == -EAGAIN && retries < MAX_RECHECKS;
}
#endif
