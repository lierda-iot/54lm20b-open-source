#include "e_badge_battery.h"
#include "battery_diagnostics.h"
#include "battery_window.h"
#include "liot_pmic_port.h"
#include "powerup_config.h"
#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/logging/log.h>

#ifdef CONFIG_E_BADGE_BATTERY_LOG
LOG_MODULE_REGISTER(badge_battery, LOG_LEVEL_INF);
#else
LOG_MODULE_REGISTER(badge_battery, LOG_LEVEL_NONE);
#endif

#ifdef CONFIG_E_BADGE_AUTO_CHARGE
BUILD_ASSERT(PROFILE_VBUS_MA == 500 && PROFILE_TYPEC_MAX_MA == 1500,
             "Expected 500 mA startup and 1500 mA Type-C maximum on CON1");
BUILD_ASSERT(IS_ENABLED(CONFIG_E_BADGE_CY572829_VERIFIED), "Confirm CON3 pack first");
/* B3435, 10 kOhm bias: move to half current by 18 C (15 C pack boundary). */
BUILD_ASSERT(PROFILE_COOL_ADC <= 582, "350 mA requires cold-zone derating");
BUILD_ASSERT(PROFILE_DEFAULT_MA == 350 && PROFILE_VTERM_MV == 4350 &&
             PROFILE_ITERM_PERCENT == 10 && PROFILE_WARM_MV == 4100,
             "Unexpected badge charge profile");
#endif

static struct charge_policy policy;
static struct battery_power power;
static struct battery_window window;
static struct e_badge_battery_view latest;
static struct k_spinlock lock;
static bool dirty;
static atomic_t running;
static bool pending;
bool e_badge_battery_adc_busy(void)
{
    return pending;
}
static void measure(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(sampling, measure);

#ifdef CONFIG_E_BADGE_AUTO_CHARGE
enum {
    VBUS_BASE = 2, TASK_UPDATE_ILIM = 0, ILIM_RUN = 1, CC_STATUS = 5, VBUS_STATUS = 7,
    USB_DEFAULT = PROFILE_VBUS_MA / 100, USB_HIGH = PROFILE_TYPEC_MAX_MA / 100,
    USB_UNKNOWN = UINT8_MAX,
};

/* Only change ILIM0. Unplugging must always restore the startup limit. */
static int set_usb_limit(uint8_t code)
{
    uint8_t actual;
    if (liot_pmic_port_write(VBUS_BASE, ILIM_RUN, code) ||
        liot_pmic_port_read(VBUS_BASE, ILIM_RUN, &actual) || actual != code ||
        liot_pmic_port_write(VBUS_BASE, TASK_UPDATE_ILIM, 1)) {
        return -EIO;
    }
    return 0;
}

/* Both workers use the system workqueue. Only poll rapidly while at 1.5 A
 * or retrying a failed downgrade. Never infer Type-C capability from VBUS. */
static void watch_usb(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(usb_watch, watch_usb);
static uint8_t usb_code = USB_DEFAULT;

static void update_usb_limit(uint8_t bus)
{
    uint8_t cc = 0;
    bool high = false;
    /* Require VBUS present without overvoltage, undervoltage or suspend. */
    if ((bus & 0x1d) == 1 && usb_code != USB_UNKNOWN &&
        !liot_pmic_port_read(VBUS_BASE, CC_STATUS, &cc)) {
        /* Exactly one CC pin must advertise 1.5 A or 3 A. */
        high = cc == 0x02 || cc == 0x03 || cc == 0x08 || cc == 0x0c;
    }
    uint8_t target = high ? USB_HIGH : USB_DEFAULT;
    if (usb_code != target) {
        if (set_usb_limit(target)) {
            LOG_ERR_RATELIMIT("USB limit update failed, restoring 500 mA");
            usb_code = USB_UNKNOWN;
            if (high && !set_usb_limit(USB_DEFAULT)) usb_code = USB_DEFAULT;
        } else {
            usb_code = target;
            LOG_INF("CON1 CC=%02x USB limit=%u mA", cc, target * 100U);
        }
    }
    if (atomic_get(&running) && usb_code != USB_DEFAULT)
        k_work_schedule(&usb_watch, K_MSEC(20));
}

static void watch_usb(struct k_work *work)
{
    ARG_UNUSED(work);
    if (!atomic_get(&running) || usb_code == USB_DEFAULT) return;
    uint8_t bus;
    if (liot_pmic_port_read(VBUS_BASE, VBUS_STATUS, &bus)) bus = 0;
    update_usb_limit(bus);
}
#endif

/* Called from the LVGL thread only. No UI calls or I2C under the lock. */
bool e_badge_battery_next(struct e_badge_battery_view *out)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    bool fresh = dirty;
    if (fresh) *out = latest;
    dirty = false;
    k_spin_unlock(&lock, key);
    return fresh;
}

/* Drain one completed event gradually into RTT. Reuse the frozen rows, without
 * a BLE stack, a second page buffer, or writes to the media USB channel. */
static void log_capture(const uint8_t *diag)
{
    static unsigned int index;
    if (diag[7] != DIAG_POST) {
        index = 0;
        return;
    }
    for (int i = 0; i < 2; ++i) {
        const uint8_t *row = diag_capture_row(index);
        if (!row) break;
        LOG_INF("BAT#%u [%d] ms=%u mV=%u uA=%d ntc=%u ch=%02x err=%02x bus=%02x",
                sys_get_le16(diag + 4), (int)index - diag[6], sys_get_le32(row + 4),
                sys_get_le16(row + 12), (int32_t)sys_get_le32(row + 8),
                sys_get_le16(row + 18), row[20], row[21], row[23]);
        index++;
    }
}

/* Preserve the first protection snapshot even after the event ring rotates.
 * BCHGERRREASON is a bit mask, independent of the software policy enum. */
static void log_fault(const struct liot_battery_sample *s, const struct charge_info *c,
                      int sensor, uint32_t ms, bool due)
{
    static struct {
        uint32_t ms;
        int sensor;
        uint8_t fault, status, error, bus, sample_bus;
        bool sampled;
    } first;
    if (!policy.fault) {
        first.fault = 0;
        return;
    }
    if (!first.fault) {
        first.ms = ms;
        first.fault = policy.fault;
        first.status = s ? s->charger_status : 0;
        first.error = s ? s->charger_error : 0;
        first.sensor = sensor;
        first.bus = c->bus;
        first.sample_bus = s ? s->vbus_status : 0;
        first.sampled = s != NULL;
    } else if (!due) {
        return;
    }
    LOG_ERR("First fault=%u ms=%u sample=%u ch=%02x err=%02x sensor=%x bus=%02x/%02x",
            first.fault, first.ms, first.sampled, first.status, first.error,
            (unsigned)first.sensor, first.sample_bus, first.bus);
    /* BCHGERRREASON can latch more than one cause at once. */
    static const char *const reason[] = {
        "NTC sensor", "VBAT sensor", "VBAT low", "trickle voltage",
        "measurement timeout", "charge timeout", "trickle timeout"
    };
    for (unsigned int i = 0; i < ARRAY_SIZE(reason); i++) {
        if (first.error & BIT(i)) LOG_ERR("BCHGERRREASON bit %u: %s", i, reason[i]);
    }
    if (first.status & 0x40) LOG_ERR("Charger die temperature high");
    if (first.bus & 0x04) LOG_ERR("VBUS overvoltage");
    if (first.bus & 0x08) LOG_ERR("VBUS undervoltage");
    if (first.bus & 0x10) LOG_ERR("VBUS suspended");
}

#define SOC_SETTLE_MS 3000U
#define SOC_BOOT_SAMPLES 5U

/* Only the SOC estimator waits. Charger, diagnostics and low-voltage alerts
 * always see the original sample, including during startup. */
static struct battery_soc sample_soc(const struct liot_battery_sample *s,
                                     const struct charge_info *c, uint32_t ms)
{
    static uint32_t start_ms, sum;
    static uint16_t low, high;
    static uint8_t count;
    static bool started, usb;
    const struct battery_soc waiting = { BATTERY_SOC_UNKNOWN, SOC_CURVE_INPUT };

    if (count == SOC_BOOT_SAMPLES) return gauge_sample(s, c, ms);
    if (!started) {
        started = true;
        start_ms = ms;
    }
    if (ms - start_ms < SOC_SETTLE_MS) return waiting;

    /* An open NTC and a floating VBAT can occur on USB-only startup. */
    if (!s || !s->voltage_mv || (s->ntc_adc == 1023 && s->voltage_mv < 3000U)) {
        count = 0;
        return waiting;
    }
    uint16_t mv = s->voltage_mv;
    if (!count || usb != s->vbus_present) {
        usb = s->vbus_present;
        count = 0;
        sum = 0;
        low = high = mv;
    }
    sum += mv;
    if (mv < low) low = mv;
    if (mv > high) high = mv;
    if (++count < SOC_BOOT_SAMPLES) return waiting;

    struct liot_battery_sample seed = *s;
    const uint32_t kept = SOC_BOOT_SAMPLES - 2U;
    seed.voltage_mv = (sum - low - high + kept / 2U) / kept;
    struct battery_soc initial = gauge_sample(&seed, c, ms);
    LOG_INF("SOC init min=%u max=%u mean=%u mV raw=%u", low, high,
            seed.voltage_mv, initial.percent);
    return initial;
}

/* Show an independent voltage estimate while the settled gauge collects its
 * five samples. Never seed the gauge or the protection policy with it. */
static uint8_t menu_percent(const struct liot_battery_sample *s)
{
    static uint32_t preview_uv;
    static bool usb;
    if (!s || !s->voltage_mv || (s->ntc_adc == 1023 && s->voltage_mv < 3000U)) {
        preview_uv = 0;
        return BATTERY_SOC_UNKNOWN;
    }
    if (power.initialized) return power.display;
    if (usb != s->vbus_present) {
        preview_uv = 0;
        usb = s->vbus_present;
    }
    uint8_t estimate = battery_soc_estimate(&preview_uv, s->voltage_mv);
    return estimate == 100 ? 99 : estimate;
}

static void process_sample(const struct liot_battery_sample *s, uint32_t ms)
{
    static uint8_t last_mode = UINT8_MAX;
    static enum power_level last_level;
    struct battery_report report;
    bool due = battery_window_push(&window, s, &report);
#ifdef CONFIG_E_BADGE_AUTO_CHARGE
    struct charge_info c = charge_step(&policy, s, -1, false);
    /* charge_step() can rewrite ILIM0 when starting a new charge. */
    if (c.valid && usb_code != USB_UNKNOWN) usb_code = c.ilim_code;
    update_usb_limit(c.valid ? c.bus : 0);
    if (c.valid) c.ilim_code = usb_code;
#else
    /* charge_step() may stop an existing charge even without a request. */
    struct charge_info c = charge_observe();
#endif
    uint8_t diag[DIAG_HEADER], sensor;
    int err = liot_pmic_port_read(3, 0x37, &sensor);
    log_fault(s, &c, err ? -1 : (int)sensor, ms, due);
    diag_update(diag, ms, s, &c, &policy, err ? -1 : (int)sensor);
    log_capture(diag);
    if (diag[3] && !diag[7]) {
        LOG_INF("Charge event=%u kind=%u ms=%u before=%u reason=%u err=%02x sensor=%02x",
                diag[4] | (diag[5] << 8), diag[3], ms, diag[6], c.reason, diag[18], diag[19]);
    }
#ifndef CONFIG_E_BADGE_CY572829_VERIFIED
    /* No assumptions about CON3 thermistor or termination calibration. */
    c.ntc = false;
#endif
    struct battery_soc raw = sample_soc(s, &c, ms);
    battery_power_update(&power, s, &c, raw.percent, ms);
    uint8_t percent = menu_percent(s);
    if (due || last_mode != diag[1] || last_level != power.level) {
        LOG_INF("VBAT=%u mV raw=%u display=%u src=%u mode=%u alert=%u",
                s ? s->voltage_mv : 0, raw.percent, percent,
                raw.source, diag[1], power.level);
        LOG_INF("valid=%u bus=%02x en=%u I=%u V=%u term=%u%% fault=%u",
                c.valid, c.bus, c.enabled, c.ma, c.mv, c.iterm_pct, policy.fault);
        LOG_INF("Live ch=%02x err=%02x sensor=%x sample_bus=%02x ilim_code=%u reason=%u",
                s ? s->charger_status : 0, s ? s->charger_error : 0,
                err ? (unsigned)-1 : (unsigned)sensor, s ? s->vbus_status : 0,
                c.ilim_code, c.reason);
        last_mode = diag[1];
        last_level = power.level;
    }
    if (due) {
        LOG_INF("10s VBAT=%u mV (%u) IBAT=%d uA (%u) NTC_ADC=%u",
                report.last.voltage_mv, report.voltages, report.last.current_ua,
                report.currents, report.last.ntc_adc);
    }
    struct e_badge_battery_view next = {
        .current_valid = s && s->current_valid,
        .current_ua = s && s->current_valid ? s->current_ua : 0,
        .mv = s ? s->voltage_mv : 0,
        .percent = percent,
        .mode = diag[1], .seconds = power.remaining, .level = power.level,
        .error = s ? s->charger_error : 0,
    };
    k_spinlock_key_t key = k_spin_lock(&lock);
    latest = next;
    dirty = true;
    k_spin_unlock(&lock, key);
}

/* Split ADC start/read so neither the K1 work item nor LVGL waits on a conversion. */
static void measure(struct k_work *work)
{
    ARG_UNUSED(work);
    static uint32_t started;
    struct liot_battery_sample s;
    int rc;
    if (!atomic_get(&running)) return;
    if (!pending) {
        started = k_uptime_get_32();
        rc = liot_pmic_battery_start(true);
        pending = !rc;
    } else {
        rc = liot_pmic_battery_read(&s);
        pending = rc == -EAGAIN && k_uptime_get_32() - started < 50U;
    }
    uint32_t delay = 5;
    if (!pending) {
        if (rc) LOG_WRN_RATELIMIT("Battery ADC unavailable: %d", rc);
        process_sample(rc ? NULL : &s, started);
        uint32_t elapsed = k_uptime_get_32() - started;
        delay = elapsed < 1000U ? 1000U - elapsed : 1000U;
    }
    if (atomic_get(&running)) k_work_schedule(&sampling, K_MSEC(delay));
}

void e_badge_battery_start(void)
{
    if (!atomic_cas(&running, 0, 1)) return;
    pending = false;
#ifdef CONFIG_E_BADGE_AUTO_CHARGE
    static bool configured;
    if (!configured) {
        configured = true;
        if (charge_init(&policy)) LOG_ERR("Charger setup failed, auto-start blocked");
    }
#else
    LOG_INF("Battery monitoring only, charger configuration unchanged");
#endif
    k_work_schedule(&sampling, K_NO_WAIT);
}

void e_badge_battery_stop(void)
{
    struct k_work_sync sync;
    if (!atomic_clear(&running)) return;
    k_work_cancel_delayable_sync(&sampling, &sync);
#ifdef CONFIG_E_BADGE_AUTO_CHARGE
    k_work_cancel_delayable_sync(&usb_watch, &sync);
    if (usb_code != USB_DEFAULT) update_usb_limit(0);
#endif
}
