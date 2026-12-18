/* BADGE V01：只控制蜂窝支路，不改写充电参数、输入限流或主控电源。 */
#include "badge_power.h"
#include "badge_reset.h"
#include "badge_pmic.h"
#include <cmsis_core.h>
#include <errno.h>
#include <string.h>
#include <limits.h>
#include <zephyr/device.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/hwinfo.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/reboot.h>
#include <hal/nrf_gpio.h>
#include <hal/nrf_uarte.h>

LOG_MODULE_REGISTER(badge_power, LOG_LEVEL_INF);

#define MODEM_NODE DT_CHOSEN(zephyr_ppp_uart)
#define MODEM_TX NRF_GPIO_PIN_MAP(1, 26)
#define MODEM_RX NRF_GPIO_PIN_MAP(1, 25)
#define GUARD_OFFSET DT_REG_ADDR(DT_NODELABEL(cat1_guard))
#define GUARD_LINE_BYTES DT_PROP(DT_NODELABEL(cpuapp_rram), write_block_size)
#define GUARD_EMPTY 0xff
#define GUARD_BUSY  0x5a

#define PMIC_ADDR          0x6b
#define START_SPREAD_MAX   100
#define START_WAIT_MS      2000
#define STABLE_SAMPLES     5
#define SAMPLE_PAUSE_MS    100
#define MAX_ON_MS          (10 * 60 * 1000)
#define REPORT_MS          5000
#define MONITOR_STACK_SIZE 3072

BUILD_ASSERT(DT_SAME_NODE(MODEM_NODE, DT_NODELABEL(uart21)));
BUILD_ASSERT(DT_PROP(MODEM_NODE, zephyr_deferred_init));
BUILD_ASSERT(GUARD_LINE_BYTES == 16 && GUARD_OFFSET % GUARD_LINE_BYTES == 0);

static const struct gpio_dt_spec s_en =
    GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), modem_power_gpios);
static const struct device *const s_bus = DEVICE_DT_GET(DT_NODELABEL(i2c30));
static const struct device *const s_rram = DEVICE_DT_GET(DT_CHOSEN(zephyr_flash_controller));
static struct k_thread s_monitor;
static K_THREAD_STACK_DEFINE(s_stack, MONITOR_STACK_SIZE);
static K_SEM_DEFINE(s_stop, 0, 1);
static int s_init_error = -ENODEV;
static bool s_active;
static bool s_attempted;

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

static int check_supply(struct measurement *const m, const bool startup)
{
    static const struct pmic_io io = {read_pmic, write_pmic, k_uptime_get, wait_adc_tick};
    return sample_supply(&io, m, startup);
}

static void log_supply(const struct measurement *const m, const int status)
{
    if (!m->complete) {
        LOG_ERR("PMIC 采样未完成：%s rc=%d", m->reason ? m->reason : "参数无效", status);
        return;
    }
    LOG_INF("VBAT=%d mV VSYS=%d mV VBUS=%d mV 状态=0x%02x 输入=%s",
            m->battery_mv, m->system_mv, m->vbus_mv, m->vbus,
            (m->vbus & VBUS_PRESENT) ? "VBUS在场" : "未检测到VBUS");
    LOG_INF("芯片温度=%d m°C 停充门限=%d m°C DIE=%u CHG=0x%02x ERR=0x%02x 判定=%s rc=%d",
            m->die_mc, m->stop_mc, m->die, m->charge, m->error, m->reason, status);
}

static int preflight(void)
{
    int bat_min = INT_MAX, sys_min = INT_MAX, bat_max = 0, sys_max = 0;
    k_msleep(START_WAIT_MS);
    unsigned int retries = 0;
    int valid = 0;
    while (valid < STABLE_SAMPLES) {
        struct measurement m = {0};
        int err = check_supply(&m, true);
        log_supply(&m, err);
        if (should_recheck(&m, err, retries)) {
            retries++;
            LOG_WRN("EN 保持关闭，状态复测 %u/%u", retries, MAX_RECHECKS);
            valid = 0;
            bat_min = sys_min = INT_MAX;
            bat_max = sys_max = 0;
            k_msleep(SAMPLE_PAUSE_MS);
            continue;
        }
        if (err) { return err; }
        valid++;
        bat_min = MIN(bat_min, m.battery_mv);
        bat_max = MAX(bat_max, m.battery_mv);
        sys_min = MIN(sys_min, m.system_mv);
        sys_max = MAX(sys_max, m.system_mv);
        if (bat_max - bat_min > START_SPREAD_MAX || sys_max - sys_min > START_SPREAD_MAX) {
            LOG_ERR("电源波动超限 VBAT=%d mV VSYS=%d mV", bat_max - bat_min, sys_max - sys_min);
            return -EAGAIN;
        }
        if (valid < STABLE_SAMPLES) { k_msleep(SAMPLE_PAUSE_MS); }
    }
    return 0;
}

/* nRF54LM20B RRAM 可逐行重写。只改专用页首行，非空或读回不符一律闭锁。 */
static int check_marker(const uint8_t expected)
{
    uint8_t line[GUARD_LINE_BYTES] = {0};
    int err = flash_read(s_rram, GUARD_OFFSET, line, sizeof(line));
    if (err) { return err; }
    for (size_t i = 0; i < sizeof(line); i++) {
        if (line[i] != expected) { return -EACCES; }
    }
    return 0;
}

static int write_marker(const uint8_t value)
{
    uint8_t line[GUARD_LINE_BYTES] __aligned(GUARD_LINE_BYTES);
    memset(line, value, sizeof(line));
    int err = flash_write(s_rram, GUARD_OFFSET, line, sizeof(line));
    return err ? err : check_marker(value);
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

static void monitor_supply(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    const int64_t start = k_uptime_get();
    int64_t report = start + REPORT_MS;
    do {
        struct measurement m = {0};
        int err = check_supply(&m, false);
        const int64_t now = k_uptime_get();
        if (!err && now - start >= MAX_ON_MS) {
            err = reject_supply(&m, "连续上电时间超限", -ETIME);
        }
        if (err) {
            /* 不等待 PPP/AT 或闪存写入。复位后由持久标记禁止再次上电。 */
            int off = cut_supply();
            LOG_ERR("供电保护触发 rc=%d，紧急关闭 EN rc=%d，保留上电锁", err, off);
            log_supply(&m, err);
            sys_reboot(SYS_REBOOT_COLD);
        }
        if (now >= report) {
            log_supply(&m, 0);
            report = now + REPORT_MS;
        }
    } while (k_sem_take(&s_stop, K_MSEC(SAMPLE_PAUSE_MS)) != 0);
}

int badge_power_start(void)
{
    if (s_attempted) { return -EALREADY; }
    s_attempted = true;
    uint32_t cause = 0;
    int err = hwinfo_get_reset_cause(&cause);
    /* 调试使能只反映当前状态，不能仅凭软件复位位判断发起者。 */
    const bool debug_enabled = (DCB->DHCSR & DCB_DHCSR_C_DEBUGEN_Msk) != 0U;
    LOG_INF("复位原因=0x%08x 读取=%d 初始关断=%d 调试使能=%d",
            cause, err, s_init_error, debug_enabled);
    if (err || s_init_error || !device_is_ready(s_rram) || !device_is_ready(s_bus)) {
        LOG_ERR("电源自检失败，检查 EN、I2C30、RRAM 及复位信息");
        return -ENODEV;
    }
    err = hwinfo_clear_reset_cause();
    if (err) { return err; }
    const int marker_status = check_marker(GUARD_EMPTY);
    err = badge_reset_check(cause, debug_enabled, marker_status);
    if (err) {
        if (marker_status) {
            LOG_ERR("上次未确认安全关机或保护区异常，禁止使能 CAT1 (%d)", err);
        } else {
            LOG_ERR("异常复位，禁止本轮上电");
        }
        return err;
    }
    if ((cause & RESET_SOFTWARE) != 0U) {
        LOG_INF("调试已启用，允许软件复位进入电源自检");
    }
    err = preflight();
    if (err) {
        LOG_ERR("电源自检失败 (%d)，EN 保持关闭", err);
        return err;
    }
    err = write_marker(GUARD_BUSY);
    if (err) {
        LOG_ERR("无法持久化上电锁 (%d)，拒绝上电", err);
        return err;
    }
    LOG_INF("电源自检通过，申请一次蜂窝上电");
    err = gpio_pin_set_dt(&s_en, 1);
    if (err) {
        int off = cut_supply();
        LOG_ERR("EN 使能失败 (%d)，回退=%d", err, off);
        return err;
    }
    s_active = true;
    k_thread_create(&s_monitor, s_stack, K_THREAD_STACK_SIZEOF(s_stack), monitor_supply,
                    NULL, NULL, NULL, K_PRIO_COOP(1), 0, K_NO_WAIT);
    LOG_INF("蜂窝 EN 已使能，监测中，等待 %u ms", CONFIG_BADGE_MODEM_POWER_SETTLE_MS);
    k_msleep(CONFIG_BADGE_MODEM_POWER_SETTLE_MS);
    err = device_init(DEVICE_DT_GET(MODEM_NODE));
    if (err) { LOG_ERR("UARTE21 初始化失败 (%d)", err); }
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
    LOG_INF("蜂窝 UART 已隔离，EN 关断 rc=%d，模组关机确认=%d", off, shutdown_confirmed);
    if (err || off || !shutdown_confirmed) { return -EIO; }
    /* 关断后再次确认 PMIC 正常，避免欠压时清除跨掉电保护。 */
    struct measurement m = {0};
    err = check_supply(&m, false);
    if (err) { log_supply(&m, err); }
    if (!err) { err = write_marker(GUARD_EMPTY); }
    return err;
}
