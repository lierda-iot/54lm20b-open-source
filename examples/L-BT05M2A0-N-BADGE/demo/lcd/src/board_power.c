#include "board_power.h"
#include "liot_log.h"

#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/regulator.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

static const struct device *const lcd_supply = DEVICE_DT_GET(DT_NODELABEL(badge_lcd_supply));
static const struct device *const backlight = DEVICE_DT_GET(DT_NODELABEL(pwm21));
static const struct gpio_dt_spec lcd_reset = GPIO_DT_SPEC_GET(DT_ALIAS(lcd_rst), gpios);
static const struct gpio_dt_spec inactive_outputs[] = {
    GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), modem_power_gpios),
#if !DT_NODE_EXISTS(DT_ALIAS(codec_power))
    /* Audio applications give the fixed-regulator driver sole GPIO ownership. */
    GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), codec_power_gpios),
#endif
};
static const struct gpio_dt_spec touch_reset =
    GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), touch_reset_gpios);

int board_lcd_hold_reset(void)
{
    LIOT_LOG_INF("board_power", "power preparation: disable modem/codec, hold LCD/TP reset");
    for (size_t i = 0; i < ARRAY_SIZE(inactive_outputs); ++i)
    {
        if (!gpio_is_ready_dt(&inactive_outputs[i]))
        {
            LIOT_LOG_ERR("board_power", "peripheral enable GPIO unavailable: index=%u",
                         (unsigned)i);
            return -ENODEV;
        }
        int ret = gpio_pin_configure_dt(&inactive_outputs[i], GPIO_OUTPUT_INACTIVE);
        if (ret < 0)
        {
            LIOT_LOG_ERR("board_power", "disable peripheral failed: index=%u error=%d", (unsigned)i,
                         ret);
            return ret;
        }
    }
    if (!gpio_is_ready_dt(&lcd_reset) || !gpio_is_ready_dt(&touch_reset) ||
        !device_is_ready(backlight))
    {
        LIOT_LOG_ERR("board_power", "reset/backlight device unavailable: LCD=%u TP=%u PWM=%u",
                     gpio_is_ready_dt(&lcd_reset), gpio_is_ready_dt(&touch_reset),
                     device_is_ready(backlight));
        return -ENODEV;
    }
    int ret = gpio_pin_configure_dt(&touch_reset, GPIO_OUTPUT_ACTIVE);
    if (ret < 0)
    {
        LIOT_LOG_ERR("board_power", "TP reset assertion failed: %d", ret);
        return ret;
    }
    ret = gpio_pin_configure_dt(&lcd_reset, GPIO_OUTPUT_ACTIVE);
    if (ret < 0)
    {
        LIOT_LOG_ERR("board_power", "LCD reset assertion failed: %d", ret);
        return ret;
    }
    ret = pwm_set(backlight, 0, PWM_USEC(1000), 0, PWM_POLARITY_NORMAL);
    if (ret < 0)
    {
        LIOT_LOG_ERR("board_power", "backlight off failed: %d", ret);
        return ret;
    }
    return 0;
}

int board_lcd_power_init(void)
{
    int ret = board_lcd_hold_reset();
    if (ret < 0)
    {
        return ret;
    }

    /* BUCK1 powers the MCU. Only BUCK2 is managed here.
     * R40=150k selects 3.0 V at reset; the panel rail is specified as 2.9 V. */
    if (!device_is_ready(lcd_supply))
    {
        LIOT_LOG_ERR("board_power", "nPM1300 BUCK2 unavailable; check P0.06/P0.07 and 1.8V I/O");
        return -ENODEV;
    }
    LIOT_LOG_INF("board_power", "nPM1300 BUCK2: configure 2900000 uV, enable, wait 20 ms");
    ret = regulator_set_voltage(lcd_supply, 2900000, 2900000);
    if (ret < 0)
    {
        LIOT_LOG_ERR("board_power", "BUCK2 voltage configuration failed: %d", ret);
        return ret;
    }
    ret = regulator_enable(lcd_supply);
    if (ret < 0)
    {
        LIOT_LOG_ERR("board_power", "BUCK2 enable failed: %d", ret);
        return ret;
    }
    k_msleep(20);
    int32_t voltage_uv;
    ret = regulator_get_voltage(lcd_supply, &voltage_uv);
    if (ret < 0)
    {
        LIOT_LOG_ERR("board_power", "BUCK2 voltage setting readback failed: %d", ret);
        return ret;
    }
    if (voltage_uv != 2900000)
    {
        LIOT_LOG_ERR("board_power", "BUCK2 voltage setting mismatch: read=%d expected=2900000 uV",
                     (int)voltage_uv);
        return -EIO;
    }
    LIOT_LOG_INF("board_power", "BUCK2 setting=%d uV; measure TP10=2.9V, TP9=1.8V separately",
                 (int)voltage_uv);
    return 0;
}
