/* BADGE V01 空载电源自检。全程保持蜂窝电源关闭，不写入上电锁。 */
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <hal/nrf_gpio.h>
#include "ws_supply.h"

#define MODEM_TX           NRF_GPIO_PIN_MAP(1, 26)
#define MODEM_RX           NRF_GPIO_PIN_MAP(1, 25)
#define SAFE_GPIO_PRIORITY 45
#define PMIC_ADDR          0x6b
#define START_WAIT_MS      2000
#define SAMPLE_PAUSE_MS    100
#define ADC_POLL_MS        1
#define START_WINDOW_MS    5000
#define INPUT_SETTLE_MS    500

BUILD_ASSERT(!DT_NODE_HAS_STATUS(DT_NODELABEL(uart21), okay));
BUILD_ASSERT(!DT_NODE_HAS_STATUS(DT_NODELABEL(lfxo), okay));
BUILD_ASSERT(IS_ENABLED(CONFIG_RTT_CONSOLE) && !IS_ENABLED(CONFIG_SERIAL));
BUILD_ASSERT(!IS_ENABLED(CONFIG_NETWORKING) && !IS_ENABLED(CONFIG_BT));

static const struct gpio_dt_spec s_en =
    GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), modem_power_gpios);
static const struct device *const s_bus = DEVICE_DT_GET(DT_NODELABEL(i2c30));
static int s_pin_status = -ENODEV;

static int init_safe_pins(void)
{
    nrf_gpio_cfg_default(MODEM_TX);
    nrf_gpio_cfg_default(MODEM_RX);
    if (gpio_is_ready_dt(&s_en)) {
        s_pin_status = gpio_pin_configure_dt(&s_en, GPIO_OUTPUT_INACTIVE);
    }
    return s_pin_status;
}

SYS_INIT(init_safe_pins, PRE_KERNEL_1, SAFE_GPIO_PRIORITY);

static int read_register(const uint16_t reg, uint8_t *const value)
{
    if (NULL == value) {
        return -EINVAL;
    }
    const uint8_t addr[] = {reg >> 8, reg & UINT8_MAX};
    return i2c_write_read(s_bus, PMIC_ADDR, addr, sizeof(addr), value, sizeof(*value));
}

static int write_register(const uint16_t reg, const uint8_t value)
{
    const uint8_t data[] = {reg >> 8, reg & UINT8_MAX, value};
    return i2c_write(s_bus, data, sizeof(data), PMIC_ADDR);
}

static void wait_adc_tick(void)
{
    k_msleep(ADC_POLL_MS);
}

static const struct pmic_io s_io = {
    .read = read_register,
    .write = write_register,
    .now = k_uptime_get,
    .wait = wait_adc_tick,
};

struct result {
    const char *stage;
    unsigned int valid;
    unsigned int retries;
    int rc;
};

static struct result check_power(void)
{
    struct result result = {.stage = "GPIO", .rc = s_pin_status};
    if (0 != result.rc) {
        printk("蜂窝 EN 初始化失败\n");
        return result;
    }
    if (!device_is_ready(s_bus)) {
        printk("I2C30 未就绪\n");
        result.stage = "BUS";
        result.rc = -ENODEV;
        return result;
    }

    /* 只复用 WS 的空载启动判据，任何出口均保持 EN 为低。 */
    struct ws_voltage_window sys = {0}, bat = {0};
    bool have_input = false, last_present = false;
    unsigned int attempt = 0;
    k_msleep(START_WAIT_MS);
    const int64_t deadline = k_uptime_get() + START_WINDOW_MS;
    while (k_uptime_get() < deadline) {
        struct measurement m;
        result.rc = ws_sample_supply(&s_io, &m, true);
        ++attempt;
        const char *reason = m.reason ? m.reason : "采样异常";
        if (!m.complete) {
            /* 主电源越界时已提前退出，不能把未采集的通道报告为零。 */
            if (strncmp(reason, "READ_", 5) == 0 || strcmp(reason, "ADC_MODE_CONFLICT") == 0) {
                result.stage = "READ";
                printk("采样未完成 N=%u %s RC=%d\n", attempt, reason, result.rc);
            } else {
                result.stage = "CHECK";
                printk("自检拦截 N=%u %s RC=%d VSYS=%dmV\n",
                       attempt, reason, result.rc, m.system_mv);
                if (strcmp(reason, "VSYS_RANGE") != 0) {
                    printk("VBAT=%dmV\n", m.battery_mv);
                }
                if (m.stop_mc || m.charge || m.error || m.die) {
                    printk("TEMP=%dmC STOP=%dmC DIE=0x%02x CHG=0x%02x ERR=0x%02x\n",
                           m.die_mc, m.stop_mc, m.die, m.charge, m.error);
                }
            }
            return result;
        }
        printk("POWER_SAMPLE N=%u VBAT=%dmV VSYS=%dmV VBUS=%dmV TEMP=%dmC "
               "STOP=%dmC VBUS_STATUS=0x%02x DIE=0x%02x CHG=0x%02x ERR=0x%02x "
               "RC=%d %s\n", attempt, m.battery_mv, m.system_mv, m.vbus_mv,
               m.die_mc, m.stop_mc, m.vbus, m.die, m.charge, m.error, result.rc, reason);
        if (should_recheck(&m, result.rc, result.retries)) {
            ++result.retries;
            result.valid = 0;
            printk("状态复测 %u/%u\n", result.retries, MAX_RECHECKS);
            k_msleep(SAMPLE_PAUSE_MS);
            continue;
        }
        if (result.rc) {
            result.stage = "CHECK";
            return result;
        }
        if (k_uptime_get() >= deadline) { break; }

        const bool present = (m.vbus & VBUS_PRESENT) != 0U;
        const bool changed = have_input && present != last_present;
        have_input = true;
        last_present = present;
        if (changed) {
            printk("USB 在场状态变化，等待 %d ms 后重新采样\n", INPUT_SETTLE_MS);
            result.valid = 0;
            k_msleep(INPUT_SETTLE_MS);
            continue;
        }
        const enum ws_window_step vs = ws_track_voltage(&sys, m.system_mv, result.valid);
        const enum ws_window_step vb = ws_track_voltage(&bat, m.battery_mv, result.valid);
        if (vs == WS_FALLING || vb == WS_FALLING) {
            printk("供电下降 VSYS_PEAK=%dmV VSYS=%dmV VBAT_PEAK=%dmV VBAT=%dmV\n",
                   sys.max, m.system_mv, bat.max, m.battery_mv);
            result.stage = "SPREAD";
            result.rc = -EAGAIN;
            return result;
        }
        if (vs == WS_SETTLE || vb == WS_SETTLE) {
            printk("供电上升，等待 %d ms 后重新采样\n", INPUT_SETTLE_MS);
            result.valid = 0;
            k_msleep(INPUT_SETTLE_MS);
            continue;
        }
        if (++result.valid == WS_STABLE_COUNT) {
            printk("VBAT_SPREAD=%dmV VSYS_SPREAD=%dmV\n", bat.max - bat.min, sys.max - sys.min);
            result.stage = "OK";
            return result;
        }
        k_msleep(SAMPLE_PAUSE_MS);
    }
    printk("供电在 %d ms 内未稳定\n", START_WINDOW_MS);
    result.stage = "SPREAD";
    result.rc = -ETIMEDOUT;
    return result;
}

int main(void)
{
    printk("POWER_SELF_TEST BEGIN\n");
    const struct result result = check_power();
    printk("POWER_SELF_TEST RESULT=%s RC=%d STAGE=%s VALID=%u RETRIES=%u\n",
           (0 == result.rc) ? "PASS" : "FAIL", result.rc, result.stage,
           result.valid, result.retries);
    return 0;
}
