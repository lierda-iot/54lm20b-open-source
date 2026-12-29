/* BADGE V01. AT-only monitor, using cat1_ppp_websocket's supply checks.
 * One system work item owns power, UART and protocol state. No ADC access
 * between the battery worker's trigger and read, no UI calls from IRQ. */
#include "cat1_at.h"
#include "../battery/e_badge_battery.h"
#include "liot_pmic_port.h"
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/hwinfo.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/pm/device_runtime.h>
#include <zephyr/sys/ring_buffer.h>
#include <hal/nrf_gpio.h>
#include <hal/nrf_uarte.h>
#include "ws_supply.h"

LOG_MODULE_REGISTER(badge_cat1, LOG_LEVEL_INF);
#define MODEM DT_ALIAS(badge_cat1)
BUILD_ASSERT(DT_PROP(MODEM, zephyr_deferred_init));
static const struct gpio_dt_spec en = GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), modem_power_gpios);
static const struct device *const uart = DEVICE_DT_GET(MODEM);
static atomic_t status, stopping, overflow;
static struct cat1_at at;
static bool powered, initialized, receiving;
static int64_t limit, settle, next_full;
static unsigned retries;
static int init_error;
static void run(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(poll, run);
static K_SEM_DEFINE(off, 0, 1);
RING_BUF_DECLARE(rx, 256);

static void isolate(void)
{
    nrf_gpio_cfg_default(NRF_GPIO_PIN_MAP(1, 26));
    nrf_gpio_cfg_default(NRF_GPIO_PIN_MAP(1, 25));
}

static int safe_pins(void)
{
    isolate();
    init_error = gpio_is_ready_dt(&en) ? gpio_pin_configure_dt(&en, GPIO_OUTPUT_INACTIVE) : -ENODEV;
    return 0;
}
SYS_INIT(safe_pins, PRE_KERNEL_1, 45);

static void finish(enum cat1_signal state)
{
    if (receiving) {
        uart_irq_rx_disable(uart);
        uart_irq_callback_user_data_set(uart, NULL, NULL);
        pm_device_runtime_put(uart);
    }
    if (initialized) {
        NRF_UARTE_Type *hw = (NRF_UARTE_Type *)DT_REG_ADDR(MODEM);
        irq_disable(DT_IRQN(MODEM));
        nrf_uarte_disable(hw);
        nrf_uarte_txrx_pins_disconnect(hw);
    }
    isolate();
    if (!init_error && gpio_pin_set_dt(&en, 0)) {
        LOG_ERR("Unable to disable CAT1 supply");
        state = CAT1_POWER;
    }
    atomic_set(&status, state);
    LOG_INF("CAT1 stopped state=%d shutdown_ack=%d", state, at.confirmed);
    k_sem_give(&off);
}

static int read_reg(uint16_t reg, uint8_t *value)
{
    return liot_pmic_port_read(reg >> 8, reg & 255, value);
}
static int write_reg(uint16_t reg, uint8_t value)
{
    return liot_pmic_port_write(reg >> 8, reg & 255, value);
}
static void wait_adc(void) { k_msleep(1); }
static const struct pmic_io io = {read_reg, write_reg, k_uptime_get, wait_adc};

static void receive(const struct device *dev, void *user)
{
    ARG_UNUSED(user);
    uint8_t buf[16];
    while (uart_irq_update(dev) > 0 && uart_irq_rx_ready(dev) > 0) {
        int n = uart_fifo_read(dev, buf, sizeof(buf));
        if (n <= 0) break;
        if (ring_buf_put(&rx, buf, n) != (uint32_t)n) atomic_set(&overflow, 1);
    }
}

static int open_uart(void)
{
    int rc = device_init(uart);
    if (rc) return rc;
    initialized = true;
    rc = pm_device_runtime_get(uart);
    if (rc < 0) return rc;
    receiving = true;
    rc = uart_irq_callback_user_data_set(uart, receive, NULL);
    if (!rc) uart_irq_rx_enable(uart);
    return rc;
}

static void exchange(int64_t now)
{
    static int64_t next_report;
    static char line[128];
    static size_t used;
    static bool discard;
    uint8_t c;
    if (atomic_clear(&overflow)) {
        LOG_WRN("UART RX overflow");
        discard = true;
    }
    for (int i = 0; i < 256 && ring_buf_get(&rx, &c, 1); ++i) {
        if (c == '\r' || c == '\n') {
            if (!discard && used) {
                line[used] = 0;
                cat1_at_line(&at, now, line);
            }
            discard = false;
            used = 0;
        } else if (c < 32 || c > 126 || used == sizeof(line)-1) {
            discard = true;
        } else if (!discard) {
            line[used++] = c;
        }
    }
    const char *cmd = cat1_at_next(&at, now, atomic_get(&stopping));
    if (cmd) {
        if (at.cmd == SHUTDOWN) LOG_INF("Requesting CAT1 shutdown");
        while (*cmd) uart_poll_out(uart, *cmd++);
        uart_poll_out(uart, '\r');
        uart_poll_out(uart, '\n');
    }
    if (atomic_set(&status, at.signal) != at.signal || now >= next_report) {
        LOG_INF("state=%d CEREG=%d last_CSQ=%d AT_failures=%u",
                at.signal, at.registration, at.csq, at.failures);
        next_report = now + 5000;
    }
}

static void later(int ms)
{
    k_work_schedule(&poll, K_MSEC(MAX(ms, 1)));
}

static void run(struct k_work *work)
{
    ARG_UNUSED(work);
    static struct ws_voltage_window sys, bat;
    static unsigned stable;
    static int last_input = -1, previous_sys;
    const int64_t tick = k_uptime_get();
    if (!powered && atomic_get(&stopping)) {
        finish(CAT1_SEARCH);
        return;
    }
    if ((!powered || !at.online) && tick >= limit) {
        LOG_ERR("CAT1 %s timeout", powered ? "registration" : "preflight");
        finish(powered ? CAT1_ERROR : CAT1_POWER);
        return;
    }
    if (e_badge_battery_adc_busy()) {
        later(1);
        return;
    }
    struct measurement m;
    bool full = !powered || tick >= next_full;
    int rc = full ? ws_sample_supply(&io, &m, !powered) : ws_read_rails(&io, &m, false);
    if (should_recheck(&m, rc, retries) && (!powered || !m.die)) {
        ++retries;
        stable = 0;
        later(powered ? 1 : 100);
        return;
    }
    if (rc) {
        finish(CAT1_POWER);
        LOG_ERR("Supply %s rc=%d VSYS=%d VBAT=%d ERR=%02x", m.reason, rc,
                m.system_mv, m.battery_mv, m.error);
        return;
    }
    if (!powered) {
        int input = !!(m.vbus & VBUS_PRESENT);
        bool changed = last_input >= 0 && input != last_input;
        last_input = input;
        enum ws_window_step vs = ws_track_voltage(&sys, m.system_mv, stable);
        enum ws_window_step vb = ws_track_voltage(&bat, m.battery_mv, stable);
        if (vs == WS_FALLING || vb == WS_FALLING) {
            LOG_ERR("Supply falling");
            finish(CAT1_POWER);
            return;
        }
        if (changed || vs == WS_SETTLE || vb == WS_SETTLE) {
            stable = 0;
            later(500);
            return;
        }
        if (++stable < WS_STABLE_COUNT) {
            later(100);
            return;
        }
        if (atomic_get(&stopping) || k_uptime_get() >= limit || gpio_pin_set_dt(&en, 1)) {
            finish(CAT1_POWER);
            return;
        }
        powered = true;
        retries = 0;
        settle = k_uptime_get() + 2000;
        limit = k_uptime_get() + 600000;
        LOG_INF("CAT1 enabled VSYS=%d VBAT=%d", m.system_mv, m.battery_mv);
        later(1);
        return;
    }
    if (full) {
        retries = 0;
        next_full = tick + 100;
    }
    if (tick >= settle) {
        if (!receiving && (rc = open_uart())) {
            LOG_ERR("UART24 init rc=%d", rc);
            finish(CAT1_ERROR);
            return;
        }
        int64_t now = k_uptime_get();
        if (!at.online && now >= limit) {
            finish(CAT1_ERROR);
            return;
        }
        bool registered = at.online;
        exchange(now);
        if (registered && !at.online) limit = now + 600000;
        if (at.done) {
            finish(at.signal);
            return;
        }
    }
    bool falling = previous_sys - m.system_mv > WS_SPREAD_MV;
    previous_sys = m.system_mv;
    later(falling ? 1 : (int)(tick + 15 - k_uptime_get()));
}

void cat1_start(void)
{
    uint32_t cause;
    const uint32_t allowed = RESET_PIN | RESET_POR | RESET_DEBUG | RESET_SOFTWARE | RESET_LOW_POWER_WAKE;
    if (init_error || hwinfo_get_reset_cause(&cause) || hwinfo_clear_reset_cause() ||
        (cause & ~allowed)) {
        LOG_ERR("CAT1 inhibited by EN/reset check");
        finish(CAT1_POWER);
        return;
    }
    at.csq = at.registration = -1;
    limit = k_uptime_get() + 7000;
    later(2000);
}

enum cat1_signal cat1_signal_get(void)
{
    return atomic_get(&status);
}

void cat1_shutdown(void)
{
    atomic_set(&stopping, 1);
    /* The worker keeps rail protection active until POWERED DOWN or timeout. */
    k_sem_take(&off, K_FOREVER);
}
