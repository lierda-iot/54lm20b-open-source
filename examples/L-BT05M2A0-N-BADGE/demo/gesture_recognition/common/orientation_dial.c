/* 沿用 accel_monitor 的 GC9B72 上电顺序。首帧完成后由面板保持静态图像。 */
#include "dial_face.h"
#include "liot_lcd.h"

#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/regulator.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(orientation_dial, LOG_LEVEL_INF);
LIOT_ADD_DISPLAY(liot_gc9b72_dev);

#define SUPPLY_UV 2900000
#define SUPPLY_WAIT_MS 20
#define COMMAND_HZ 8000000U
#define BRIGHTNESS_PERCENT 30
#define RESET_MS 100
#define RELEASE_MS 120
#define BL_CHANNEL 0
#define BL_PERIOD PWM_USEC(1000)
#define DIAL_STACK 4096
#define DIAL_PRIORITY 9

BUILD_ASSERT(0 == DIAL_SIZE % DIAL_ROWS);
BUILD_ASSERT(DIAL_ROWS == CONFIG_OPENSDK_LCD_GC9B72_CHUNK_LINES);

static const struct device *const s_supply = DEVICE_DT_GET(DT_NODELABEL(badge_lcd_supply));
static const struct device *const s_backlight = DEVICE_DT_GET(DT_NODELABEL(pwm21));
static const struct gpio_dt_spec s_reset = GPIO_DT_SPEC_GET(DT_ALIAS(lcd_rst), gpios);
static uint16_t s_pixels[DIAL_SIZE * DIAL_ROWS];

static int write_dial(liot_lcd_handle_t panel)
{
    if (NULL == panel) {
        return -ENODEV;
    }
    const liot_lcd_Device_info_t *info = liot_lcd_get_info(panel);
    if (NULL == info || DIAL_SIZE != info->width || DIAL_SIZE != info->height) {
        return -EINVAL;
    }

    for (int y = 0; y < DIAL_SIZE; y += DIAL_ROWS) {
        const liot_lcd_area_t area = {0, y, DIAL_SIZE - 1, y + DIAL_ROWS - 1};
        draw_dial_strip(s_pixels, y);
        const int rc = liot_lcd_write_area(panel, &area, s_pixels, 0, false);
        if (0 != rc) {
            return rc;
        }
    }
    return liot_lcd_set_brightness(panel, BRIGHTNESS_PERCENT);
}

static int start_dial(void)
{
    if (!device_is_ready(s_supply) || !device_is_ready(s_backlight) || !gpio_is_ready_dt(&s_reset)) {
        return -ENODEV;
    }
    int rc = gpio_pin_configure_dt(&s_reset, GPIO_OUTPUT_ACTIVE);
    if (0 == rc) {
        rc = pwm_set(s_backlight, BL_CHANNEL, BL_PERIOD, 0, PWM_POLARITY_NORMAL);
    }
    if (0 == rc) {
        rc = regulator_set_voltage(s_supply, SUPPLY_UV, SUPPLY_UV);
    }
    if (0 == rc) {
        rc = regulator_enable(s_supply);
    }
    if (0 != rc) {
        return rc;
    }

    k_msleep(SUPPLY_WAIT_MS);
    int32_t setting = 0;
    rc = regulator_get_voltage(s_supply, &setting);
    if (0 == rc && SUPPLY_UV != setting) {
        rc = -EIO;
    }
    const liot_lcd_config_t config = {
        .lcdDev = &liot_gc9b72_dev,
        .interface = {
            .type = LIOT_LCD_INTERFACE_QSPI,
            .qspi = {.speed = CONFIG_OPENSDK_LCD_FREQ_HZ, .command_speed = COMMAND_HZ, .sync = true},
            .blk = {.type = LIOT_LCD_BACKLIGHT_PWM, .initial_level = 0},
            .rst = {.assert_ms = RESET_MS, .release_ms = RELEASE_MS},
        },
    };
    liot_lcd_handle_t panel = NULL;
    if (0 == rc) {
        rc = liot_lcd_init_ex(&config, &panel);
    }
    if (0 == rc) {
        rc = write_dial(panel);
    }
    if (0 != rc) {
        if (NULL != panel) {
            (void)liot_lcd_close(panel);
        }
        (void)gpio_pin_set_dt(&s_reset, 1);
        (void)regulator_disable(s_supply);
    }
    return rc;
}

static void dial_thread(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    const int rc = start_dial();
    if (0 != rc) {
        LOG_ERR("固定表盘初始化失败 %d，其他功能继续运行", rc);
    } else {
        LOG_INF("方向表盘首帧完成");
    }
}

K_THREAD_DEFINE(s_dial_thread, DIAL_STACK, dial_thread, NULL, NULL, NULL, DIAL_PRIORITY, 0, 0);
