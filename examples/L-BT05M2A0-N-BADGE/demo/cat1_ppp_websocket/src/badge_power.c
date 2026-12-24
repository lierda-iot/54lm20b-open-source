/* BADGE V01：只控制蜂窝支路，不改写充电参数、输入限流或主控电源。 */
#include "badge_power.h"
#include "badge_reset.h"
#include "ws_supply.h"
#include <string.h>
#include <cmsis_core.h>
#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/hwinfo.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <hal/nrf_gpio.h>
#include <hal/nrf_uarte.h>

LOG_MODULE_REGISTER(badge_power, LOG_LEVEL_INF);

#define MODEM_NODE DT_CHOSEN(zephyr_ppp_uart)
#define MODEM_TX NRF_GPIO_PIN_MAP(1, 26)
#define MODEM_RX NRF_GPIO_PIN_MAP(1, 25)
#define PMIC_ADDR          0x6b
#define START_WINDOW_MS    5000U
#define START_WAIT_MS      2000
#define RAIL_INTERVAL_MS   15
#define SAMPLE_PAUSE_MS    100
#define INPUT_SETTLE_MS    500U
#define AUX_INTERVAL_MS    100
#define MAX_ON_MS          (CONFIG_BADGE_MODEM_MAX_ON_S * 1000LL)
#define REPORT_MS          5000
#define MONITOR_STACK_SIZE 3072

BUILD_ASSERT(DT_SAME_NODE(MODEM_NODE, DT_NODELABEL(uart21)));
BUILD_ASSERT(DT_PROP(MODEM_NODE, zephyr_deferred_init));

static const struct gpio_dt_spec s_en =
    GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), modem_power_gpios);
static const struct device *const s_bus = DEVICE_DT_GET(DT_NODELABEL(i2c30));
static struct k_thread s_monitor;
static K_THREAD_STACK_DEFINE(s_stack, MONITOR_STACK_SIZE);
static K_SEM_DEFINE(s_stop, 0, 1);
static int s_init_error = -ENODEV;
static bool s_active;
static bool s_attempted;
static atomic_t s_fault;
static atomic_t s_signal_monitor;
static int64_t s_power_start_ms;

int badge_power_fault(void)
{
    return (int)atomic_get(&s_fault);
}

/* 采样参数与判定逻辑见 badge_pmic.h。 */

static int init_safe_pins(void)
{
    nrf_gpio_cfg_default(MODEM_TX);
    nrf_gpio_cfg_default(MODEM_RX);
    if (gpio_is_ready_dt(&s_en)) {
        s_init_error = gpio_pin_configure_dt(&s_en, GPIO_OUTPUT_INACTIVE);
    }
    return s_init_error;
}

/* GPIO 驱动完成后、网络初始化前拉低 EN；更早阶段由板级 R45 下拉。 */
SYS_INIT(init_safe_pins, PRE_KERNEL_1, 45);

static int read_pmic(const uint16_t reg, uint8_t *const value)
{
    const uint8_t addr[] = {reg >> 8, reg & UINT8_MAX};
    return i2c_write_read(s_bus, PMIC_ADDR, addr, sizeof(addr), value, 1);
}

static int write_pmic(const uint16_t reg, const uint8_t value)
{
    const uint8_t packet[] = {reg >> 8, reg & UINT8_MAX, value};
    return i2c_write(s_bus, packet, sizeof(packet), PMIC_ADDR);
}

static void wait_adc_tick(void)
{
    k_msleep(1);
}

static const struct pmic_io s_io = {read_pmic, write_pmic, k_uptime_get, wait_adc_tick};

static int check_supply(struct measurement *const m, const bool startup)
{
    return ws_sample_supply(&s_io, m, startup);
}

static void log_supply(const struct measurement *const m, const int status)
{
    if (!m->complete) {
        LOG_ERR("Power check stopped: %s rc=%d", m->reason ? m->reason : "INVALID_ARGUMENT", status);
        if (m->reason && !strcmp(m->reason, "VSYS_RANGE")) {
            LOG_ERR("VSYS=%d mV", m->system_mv);
        } else if (m->reason && !strcmp(m->reason, "VBAT_RANGE")) {
            LOG_ERR("VSYS=%d mV VBAT=%d mV", m->system_mv, m->battery_mv);
        } else if (m->error || m->charge || m->die || m->stop_mc) {
            LOG_ERR("DIE=%u temp=%d mC limit=%d mC CHG=0x%02x ERR=0x%02x",
                    m->die, m->die_mc, m->stop_mc, m->charge, m->error);
        }
        return;
    }
    LOG_INF("VBAT=%d mV VSYS=%d mV VBUS=%d mV status=0x%02x input=%s",
            m->battery_mv, m->system_mv, m->vbus_mv, m->vbus,
            (m->vbus & VBUS_PRESENT) ? "PRESENT" : "ABSENT");
    LOG_INF("temp=%d mC limit=%d mC DIE=%u CHG=0x%02x ERR=0x%02x reason=%s rc=%d",
            m->die_mc, m->stop_mc, m->die, m->charge, m->error, m->reason, status);
}

static int preflight(void)
{
    struct ws_voltage_window sys = {0}, bat = {0};
    unsigned int retries = 0, valid = 0;
    bool have_input = false, last_present = false;
    k_msleep(START_WAIT_MS);
    const int64_t deadline = k_uptime_get() + START_WINDOW_MS;
    while (k_uptime_get() < deadline) {
        struct measurement m;
        int err = check_supply(&m, true);
        log_supply(&m, err);
        if (should_recheck(&m, err, retries)) {
            ++retries;
            LOG_WRN("CAT1 off, rechecking power %u/%u", retries, MAX_RECHECKS);
            valid = 0;
            k_msleep(SAMPLE_PAUSE_MS);
            continue;
        }
        if (err) { return err; }
        if (k_uptime_get() >= deadline) { break; }

        const bool present = (m.vbus & VBUS_PRESENT) != 0U;
        const bool changed = have_input && present != last_present;
        have_input = true;
        last_present = present;
        if (changed) {
            LOG_WRN("USB input changed to %s, CAT1 off, settling %u ms",
                    present ? "PRESENT" : "ABSENT", INPUT_SETTLE_MS);
            valid = 0;
            k_msleep(INPUT_SETTLE_MS);
            continue;
        }
        const enum ws_window_step vs = ws_track_voltage(&sys, m.system_mv, valid);
        const enum ws_window_step vb = ws_track_voltage(&bat, m.battery_mv, valid);
        if (vs == WS_FALLING || vb == WS_FALLING) {
            LOG_ERR("Supply falling: VSYS peak=%d now=%d VBAT peak=%d now=%d",
                    sys.max, m.system_mv, bat.max, m.battery_mv);
            return -EAGAIN;
        }
        if (vs == WS_SETTLE || vb == WS_SETTLE) {
            LOG_WRN("Supply rising, CAT1 off, settling %u ms", INPUT_SETTLE_MS);
            valid = 0;
            k_msleep(INPUT_SETTLE_MS);
            continue;
        }
        if (++valid == WS_STABLE_COUNT) { return 0; }
        k_msleep(SAMPLE_PAUSE_MS);
    }
    LOG_ERR("Power did not stabilize in %u ms, CAT1 off", START_WINDOW_MS);
    return -ETIMEDOUT;
}

/* 本次会话的终点。屏蔽迟到的异步回调，再隔离 TX/RX，最后关闭 U12。 */
static int cut_supply(void)
{
    NRF_UARTE_Type *const uart = (NRF_UARTE_Type *)DT_REG_ADDR(MODEM_NODE);
    const unsigned int key = irq_lock();
    irq_disable(DT_IRQN(MODEM_NODE));
    nrf_uarte_disable(uart);
    nrf_uarte_txrx_pins_disconnect(uart);
    nrf_gpio_cfg_default(MODEM_TX);
    nrf_gpio_cfg_default(MODEM_RX);
    int err = gpio_pin_set_dt(&s_en, 0);
    irq_unlock(key);
    return err;
}

int badge_power_enter_monitor(void)
{
    /* 与单核上的供电监测线程串行判定，截止时刻本身已不允许切换。 */
    k_sched_lock();
    int err = badge_power_guard(badge_power_fault(), k_uptime_get() - s_power_start_ms,
                                MAX_ON_MS, false);
    if (!err && !s_active) { err = -EACCES; }
    if (!err) { atomic_set(&s_signal_monitor, 1); }
    k_sched_unlock();
    return err;
}

static void monitor_supply(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    const int64_t start = s_power_start_ms;
    int64_t report = start + REPORT_MS;
    int64_t next_full = start;
    unsigned int conflicts = 0;
    bool weak = false, charge_timeout = false;
    int previous_sys = 0;
    do {
        struct measurement m;
        const int64_t tick = k_uptime_get();
        const bool full = tick >= next_full;
        int err = full ? check_supply(&m, false) : ws_read_rails(&s_io, &m, false);
        const int64_t now = k_uptime_get();
        /* 只允许完整样本的 USB 状态矛盾短暂复核。温度、主电源与测量失败立即保护。 */
        if (should_recheck(&m, err, conflicts) && !m.die) {
            ++conflicts;
            LOG_WRN("VBUS recheck %u/%u: %d mV status=0x%02x VSYS=%d mV",
                    conflicts, MAX_RECHECKS, m.vbus_mv, m.vbus, m.system_mv);
            next_full = now;
            err = 0;
        } else if (full && !err) {
            conflicts = 0;
            next_full = tick + AUX_INTERVAL_MS;
            const bool low_input = (m.vbus & VBUS_PRESENT) && m.vbus_mv < USB_MIN_MV;
            const bool timeout = m.error == WS_CHARGE_TIMEOUT;
            if ((low_input && !weak) || (timeout && !charge_timeout)) {
                LOG_WRN("Power advisory: VBUS=%d mV status=0x%02x ERR=0x%02x, checking rails",
                        m.vbus_mv, m.vbus, m.error);
                next_full = now;
            }
            weak = low_input;
            charge_timeout = timeout;
        }
        if (!err && badge_power_guard(err, now - start, MAX_ON_MS, atomic_get(&s_signal_monitor))) {
            err = reject_supply(&m, "CAT1_ON_TIMEOUT", -ETIME);
        }
        if (err) {
            atomic_set(&s_fault, err);
            int off = cut_supply();
            LOG_ERR("POWER TRIP rc=%d CAT1 EN off rc=%d, M20B running, no retry", err, off);
            log_supply(&m, err);
            return;
        }
        if (full && !conflicts && now >= report) {
            log_supply(&m, 0);
            report = now + REPORT_MS;
        }
        /* 以采样开始时间为基准。明显下跌或状态冲突时尽快复核，至少让出 1 ms。 */
        const bool falling = previous_sys - m.system_mv > WS_SPREAD_MV;
        previous_sys = m.system_mv;
        const int64_t left = tick + RAIL_INTERVAL_MS - k_uptime_get();
        const int delay = falling || conflicts || left < 1 ? 1 : (int)left;
        if (k_sem_take(&s_stop, K_MSEC(delay)) == 0) { return; }
    } while (true);
}

int badge_power_start(void)
{
    if (s_attempted) { return -EALREADY; }
    s_attempted = true;
    uint32_t cause = 0;
    int err = hwinfo_get_reset_cause(&cause);
    /* 调试使能仅供日志诊断，不参与 CAT1 上电判定。 */
    const bool debug_enabled = (DCB->DHCSR & DCB_DHCSR_C_DEBUGEN_Msk) != 0U;
    LOG_INF("Reset=0x%08x read_rc=%d EN_init=%d debug=%d",
            cause, err, s_init_error, debug_enabled);
    if (s_init_error || !device_is_ready(s_bus)) {
        LOG_ERR("Unsafe EN or I2C30 unavailable, CAT1 inhibited");
        return s_init_error ? s_init_error : -ENODEV;
    }
    if (!err) { err = hwinfo_clear_reset_cause(); }
    if (err) {
        LOG_ERR("Reset info unavailable rc=%d, diagnostics only", err);
        (void)preflight();
        return err;
    }
    err = badge_start_check(cause, preflight);
    if (err) {
        LOG_ERR("CAT1 inhibited: %s rc=%d, M20B running",
                err == -ECANCELED ? "RESET_BLOCKED" : "POWER_CHECK_FAILED", err);
        return err;
    }
    LOG_INF("Power check passed, enabling CAT1 once");
    err = gpio_pin_set_dt(&s_en, 1);
    if (err) {
        int off = cut_supply();
        LOG_ERR("CAT1 EN failed (%d), off rc=%d", err, off);
        return err;
    }
    s_active = true;
    s_power_start_ms = k_uptime_get();
    k_thread_create(&s_monitor, s_stack, K_THREAD_STACK_SIZEOF(s_stack), monitor_supply,
                    NULL, NULL, NULL, K_PRIO_COOP(1), 0, K_NO_WAIT);
    if (badge_power_fault()) { return badge_power_fault(); }
    LOG_INF("CAT1 EN on, monitoring, settling %u ms, max_on_s=%d rails_ms=%d",
            CONFIG_BADGE_MODEM_POWER_SETTLE_MS, CONFIG_BADGE_MODEM_MAX_ON_S, RAIL_INTERVAL_MS);
    const int64_t settled = k_uptime_get() + CONFIG_BADGE_MODEM_POWER_SETTLE_MS;
    while (!badge_power_fault()) {
        const int64_t left = settled - k_uptime_get();
        if (left <= 0) { break; }
        k_msleep((int32_t)MIN(left, 20));
    }
    if (badge_power_fault()) { return badge_power_fault(); }
    /* 初始化会应用默认引脚配置，避免监测线程在应用期间切走。 */
    k_sched_lock();
    err = badge_power_fault();
    if (!err) { err = device_init(DEVICE_DT_GET(MODEM_NODE)); }
    k_sched_unlock();
    if (badge_power_fault()) {
        (void)cut_supply();
        return badge_power_fault();
    }
    if (err) { LOG_ERR("UARTE21 init failed (%d)", err); }
    return err;
}

bool badge_power_active(void)
{
    return s_active;
}

int badge_power_finish(const bool shutdown_confirmed)
{
    if (!s_active) { return 0; }
    k_sem_give(&s_stop);
    int err = k_thread_join(&s_monitor, K_FOREVER);
    int off = cut_supply();
    s_active = false;
    LOG_INF("CAT1 UART isolated, EN off rc=%d, module shutdown confirmed=%d",
            off, shutdown_confirmed);
    if (badge_power_fault()) { return badge_power_fault(); }
    if (err || off || !shutdown_confirmed) { return -EIO; }
    /* 正常释放蜂窝支路后仍复查电压，不操作主控电源。 */
    struct measurement m = {0};
    err = check_supply(&m, false);
    log_supply(&m, err);
    return err;
}
