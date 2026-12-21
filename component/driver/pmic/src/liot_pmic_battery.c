#include "liot_pmic.h"
#include "liot_pmic_port.h"
#include <errno.h>

/* nPM1300 PS, MAIN, SYSREG, BCHARGER and ADC. Only ADC tasks and ADC
 * events are written. In particular, never consume the power key's VBUS events. */
#define MAIN                0x00U
#define ADC_EVENTS          0x02U
#define ADC_CLEAR           0x03U
#define VBAT_READY          0x01U
#define NTC_READY           0x02U
#define IBAT_READY          0x40U
#define SYSREG              0x02U
#define VBUS_STATUS         0x07U
#define VBUS_PRESENT        0x01U
#define VBUS_PROTECTION     0x0cU
#define VBUS_SUSPENDED      0x10U
#define BCHARGER            0x03U
#define ISET_MSB            0x08U
#define CHARGE_STATUS       0x34U
#define ERROR_REASON        0x36U
#define COMPLETE            0x02U
#define TRICKLE             0x04U
#define CONSTANT_CURRENT    0x08U
#define CONSTANT_VOLTAGE    0x10U
#define DIE_HOT             0x40U
#define SUPPLEMENT          0x80U
#define ADC                 0x05U
#define TASK_VBAT           0x00U
#define TASK_NTC            0x01U
#define NTC_SELECT          0x0aU
#define ADC_RESULTS         0x10U
#define IBAT_ENABLE         0x24U

static uint8_t pending;

int liot_pmic_battery_start(bool with_current)
{
    pending = 0;
    uint8_t events = with_current ? VBAT_READY | IBAT_READY | NTC_READY : VBAT_READY;
    int ret = 0;
    if (with_current)
    {
        ret = liot_pmic_port_write(ADC, IBAT_ENABLE, 1U);
    }
    if (!ret)
    {
        ret = liot_pmic_port_write(MAIN, ADC_CLEAR, events);
    }
    if (!ret)
    {
        ret = liot_pmic_port_write(ADC, TASK_VBAT, 1U);
    }
    if (!ret && with_current)
    {
        ret = liot_pmic_port_write(ADC, TASK_NTC, 1U);
    }
    if (!ret)
    {
        pending = events;
    }
    return ret;
}

static enum liot_charge_state classify(uint8_t bus, uint8_t status, uint8_t error)
{
    if (!(bus & VBUS_PRESENT))
    {
        return LIOT_CHARGE_BATTERY;
    }
    if (error || (bus & VBUS_PROTECTION))
    {
        return LIOT_CHARGE_FAULT;
    }
    if ((status & DIE_HOT) || (bus & VBUS_SUSPENDED))
    {
        return LIOT_CHARGE_PAUSED;
    }
    if (status & SUPPLEMENT)
    {
        return LIOT_CHARGE_SUPPLEMENT;
    }
    if (status & COMPLETE)
    {
        return LIOT_CHARGE_COMPLETE;
    }
    if (status & TRICKLE)
    {
        return LIOT_CHARGE_TRICKLE;
    }
    if (status & CONSTANT_CURRENT)
    {
        return LIOT_CHARGE_CC;
    }
    if (status & CONSTANT_VOLTAGE)
    {
        return LIOT_CHARGE_CV;
    }
    return LIOT_CHARGE_USB_IDLE;
}

/* ADCIBATMEASSTATUS and full scale factors per nPM1300 System Monitor.
 * Do not invent a current if the conversion or programmed limits are invalid. */
static void read_current(struct liot_battery_sample *sample, const uint8_t *adc)
{
    uint8_t status = adc[0];
    sample->current_status = status;
    sample->current_adc = (adc[8] << 2) | ((adc[10] >> 4) & 3U);
    if (status == 0x08U) /* VBUS powering the load, battery idle */
    {
        sample->current_valid = true;
        return;
    }
    uint8_t limits[4];
    if (liot_pmic_port_read_burst(BCHARGER, ISET_MSB, limits, sizeof(limits)))
    {
        return;
    }
    int32_t full_scale;
    if (status == 0x04U)
    {
        unsigned int code = (limits[2] << 1) | (limits[3] & 1U);
        if (code != 84U && code != 415U)
        {
            return;
        }
        full_scale = code == 84U ? 224000 : 1120000;
    }
    else if (status == 0x0cU || status == 0x0dU || status == 0x0fU)
    {
        int32_t code = (limits[0] << 1) | (limits[1] & 1U);
        if (code < 16 || code > 400)
        {
            return;
        }
        full_scale = -code * 2500; /* 2 mA per step, 1.25 full scale */
    }
    else
    {
        return;
    }
    sample->current_ua = (sample->current_adc * full_scale) / 1023;
    sample->current_valid = true;
}

int liot_pmic_battery_read(struct liot_battery_sample *sample)
{
    if (!sample || !pending)
    {
        return -EINVAL;
    }
    uint8_t ready, bus, adc[11];
    struct liot_battery_sample result = {0};
    int ret = liot_pmic_port_read(MAIN, ADC_EVENTS, &ready);
    if (ret)
    {
        return ret;
    }
    bool with_current = (pending & IBAT_READY) != 0;
    /* IBAT ready also guarantees the associated VBAT conversion is complete. */
    if (!(ready & (with_current ? IBAT_READY : VBAT_READY)))
    {
        return -EAGAIN;
    }
    pending = 0;
    ret = liot_pmic_port_read_burst(ADC, ADC_RESULTS, adc, with_current ? sizeof(adc) : 6);
    if (!ret)
    {
        ret = liot_pmic_port_read(BCHARGER, CHARGE_STATUS, &result.charger_status);
    }
    if (!ret)
    {
        ret = liot_pmic_port_read(BCHARGER, ERROR_REASON, &result.charger_error);
    }
    if (!ret)
    {
        ret = liot_pmic_port_read(SYSREG, VBUS_STATUS, &bus);
    }
    if (ret)
    {
        return ret;
    }
    /* ADCVBATRESULTMSB and ADCGP0RESULTLSBS[1:0], 5 V full scale. */
    unsigned int raw = (adc[1] << 2) | (adc[5] & 3U);
    if (raw == 0U || raw == 1023U)
    {
        return -ENODATA;
    }
    result.voltage_adc = raw;
    result.vbus_status = bus;
    result.voltage_mv = (raw * 5000U + 512U) / 1024U;
    result.vbus_present = (bus & VBUS_PRESENT) != 0;
    result.state = classify(bus, result.charger_status, result.charger_error);
    if (with_current)
    {
        read_current(&result, adc);
        uint8_t sel;
        if ((ready & NTC_READY) && !liot_pmic_port_read(ADC, NTC_SELECT, &sel))
        {
            static const uint32_t resistance[] = {0, 10000, 47000, 100000};
            result.ntc_reference_ohms = resistance[sel & 3U];
            result.ntc_adc = (adc[2] << 2) | ((adc[5] >> 2) & 3U);
        }
    }
    *sample = result;
    return 0;
}
