#include "board_power.h"

#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/regulator.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

static const struct device *const lcd_supply =
    DEVICE_DT_GET(DT_NODELABEL(badge_lcd_supply));
static const struct device *const backlight = DEVICE_DT_GET(DT_NODELABEL(pwm21));
static const struct gpio_dt_spec lcd_reset = GPIO_DT_SPEC_GET(DT_ALIAS(lcd_rst), gpios);
static const struct gpio_dt_spec inactive_outputs[] = {
    GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), modem_power_gpios),
    GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), codec_power_gpios),
};
static const struct gpio_dt_spec touch_reset =
    GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), touch_reset_gpios);

int board_lcd_power_init(void)
{
    for (size_t i = 0; i < ARRAY_SIZE(inactive_outputs); ++i) {
        if (!gpio_is_ready_dt(&inactive_outputs[i])) {
            return -ENODEV;
        }
        int ret = gpio_pin_configure_dt(&inactive_outputs[i], GPIO_OUTPUT_INACTIVE);
        if (ret < 0) {
            return ret;
        }
    }
    if (!gpio_is_ready_dt(&lcd_reset) || !gpio_is_ready_dt(&touch_reset) ||
        !device_is_ready(backlight)) {
        return -ENODEV;
    }
    int ret = gpio_pin_configure_dt(&touch_reset, GPIO_OUTPUT_ACTIVE);
    if (ret < 0) {
        return ret;
    }
    ret = gpio_pin_configure_dt(&lcd_reset, GPIO_OUTPUT_ACTIVE);
    if (ret < 0) {
        return ret;
    }
    ret = pwm_set(backlight, 0, PWM_USEC(1000), 0, PWM_POLARITY_NORMAL);
    if (ret < 0) {
        return ret;
    }

    /* BUCK1 powers the MCU. Only BUCK2 is managed here.
     * R40=150k selects 3.0 V at reset; the panel rail is specified as 2.9 V. */
    if (!device_is_ready(lcd_supply)) {
        printk("[BADGE POWER] nPM1300 BUCK2 unavailable; check P0.06/P0.07 and 1.8V\n");
        return -ENODEV;
    }
    ret = regulator_set_voltage(lcd_supply, 2900000, 2900000);
    if (ret < 0) {
        return ret;
    }
    ret = regulator_enable(lcd_supply);
    if (ret < 0) {
        return ret;
    }
    k_msleep(20);
    int32_t voltage_uv;
    ret = regulator_get_voltage(lcd_supply, &voltage_uv);
    if (ret < 0) {
        return ret;
    }
    if (voltage_uv != 2900000) {
        return -EIO;
    }
    printk("[BADGE POWER] BUCK2 target=%d uV; verify TP10=2.9V, TP9=1.8V\n",
           (int)voltage_uv);
    return 0;
}
