#include "accel_monitor.h"
#include "liot_lcd.h"
#include "lvgl.h"

#include <errno.h>
#include <inttypes.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/regulator.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

LOG_MODULE_REGISTER(accel_display, LOG_LEVEL_INF);

#define PANEL_SIZE 360
#define STRIP_ROWS 24
#define LCD_SUPPLY_UV 2900000
#define LCD_SUPPLY_WAIT_MS 20
#define LCD_COMMAND_HZ 8000000U
#define LCD_BRIGHTNESS_PERCENT 30
#define DISPLAY_POLL_MS 20

LIOT_ADD_DISPLAY(liot_gc9b72_dev);
BUILD_ASSERT(LV_COLOR_DEPTH == 16 && sizeof(lv_color_t) == sizeof(uint16_t),
             "The panel expects RGB565 pixels");

static const struct device *const lcd_supply = DEVICE_DT_GET(DT_NODELABEL(badge_lcd_supply));
static const struct device *const backlight = DEVICE_DT_GET(DT_NODELABEL(pwm21));
static const struct gpio_dt_spec lcd_reset = GPIO_DT_SPEC_GET(DT_ALIAS(lcd_rst), gpios);
static liot_lcd_handle_t panel;
static lv_color_t pixels[PANEL_SIZE * STRIP_ROWS] __aligned(4);
static lv_disp_draw_buf_t draw_buffer;
static lv_disp_drv_t display_driver;
static lv_obj_t *labels[3];
static lv_obj_t *status_label;
static int flush_error;

static int panel_start(void)
{
    if (!device_is_ready(lcd_supply) || !device_is_ready(backlight) ||
        !gpio_is_ready_dt(&lcd_reset)) {
        return -ENODEV;
    }
    int result = gpio_pin_configure_dt(&lcd_reset, GPIO_OUTPUT_ACTIVE);

    if (result == 0) {
        result = pwm_set(backlight, 0, PWM_USEC(1000), 0, PWM_POLARITY_NORMAL);
    }
    if (result == 0) {
        result = regulator_set_voltage(lcd_supply, LCD_SUPPLY_UV, LCD_SUPPLY_UV);
    }
    if (result == 0) {
        result = regulator_enable(lcd_supply);
    }
    if (result != 0) {
        return result;
    }
    k_msleep(LCD_SUPPLY_WAIT_MS);
    int32_t supply_setting;

    result = regulator_get_voltage(lcd_supply, &supply_setting);
    if (result != 0 || supply_setting != LCD_SUPPLY_UV) {
        (void)regulator_disable(lcd_supply);
        return result != 0 ? result : -EIO;
    }

    const liot_lcd_config_t config = {
        .lcdDev = &liot_gc9b72_dev,
        .interface = {
            .type = LIOT_LCD_INTERFACE_QSPI,
            .qspi = {
                .speed = CONFIG_OPENSDK_LCD_FREQ_HZ,
                .command_speed = LCD_COMMAND_HZ,
                .sync = true,
            },
            .blk = {.type = LIOT_LCD_BACKLIGHT_PWM, .initial_level = 0},
            .rst = {.assert_ms = 100, .release_ms = 120},
        },
    };

    result = liot_lcd_init_ex(&config, &panel);
    if (result == 0) {
        const liot_lcd_Device_info_t *info = liot_lcd_get_info(panel);

        if (info == NULL || info->width != PANEL_SIZE || info->height != PANEL_SIZE) {
            result = -EINVAL;
        } else {
            result = liot_lcd_clear_screen(panel, 0);
        }
    }
    if (result == 0) {
        result = liot_lcd_set_brightness(panel, LCD_BRIGHTNESS_PERCENT);
    }
    if (result != 0) {
        if (panel != NULL) {
            (void)liot_lcd_close(panel);
            panel = NULL;
        }
        (void)gpio_pin_set_dt(&lcd_reset, 1);
        (void)regulator_disable(lcd_supply);
    }
    return result;
}

static void flush_panel(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *data)
{
    const liot_lcd_area_t region = {area->x1, area->y1, area->x2, area->y2};
    int result = liot_lcd_write_area(panel, &region, (const uint16_t *)data,
                                     0, LV_COLOR_16_SWAP != 0);

    if (result != 0 && flush_error == 0) {
        flush_error = result;
    }
    lv_disp_flush_ready(driver);
}

static lv_obj_t *make_label(lv_obj_t *screen, int y, lv_color_t color)
{
    lv_obj_t *label = lv_label_create(screen);

    lv_obj_set_width(label, 238);
    lv_obj_set_style_text_color(label, color, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, y);
    return label;
}

static lv_disp_t *start_ui(void)
{
    lv_init();
    lv_disp_draw_buf_init(&draw_buffer, pixels, NULL, ARRAY_SIZE(pixels));
    lv_disp_drv_init(&display_driver);
    display_driver.hor_res = PANEL_SIZE;
    display_driver.ver_res = PANEL_SIZE;
    display_driver.flush_cb = flush_panel;
    display_driver.draw_buf = &draw_buffer;
    lv_disp_t *display = lv_disp_drv_register(&display_driver);

    if (display == NULL) {
        return NULL;
    }
    lv_obj_t *screen = lv_disp_get_scr_act(display);

    lv_obj_set_style_bg_color(screen, lv_color_hex(0x101820), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    for (size_t axis = 0; axis < ARRAY_SIZE(labels); ++axis) {
        labels[axis] = make_label(screen, -68 + (int)axis * 53, lv_color_white());
    }
    status_label = make_label(screen, 104, lv_color_hex(0x78d1e1));
    return display;
}

static void show_sample(const struct accel_sample *sample)
{
    static const char axes[] = "XYZ";
    const int32_t values[] = {sample->mg.x, sample->mg.y, sample->mg.z};

    for (size_t axis = 0; axis < ARRAY_SIZE(labels); ++axis) {
        if (sample->state == ACCEL_VALID) {
            lv_label_set_text_fmt(labels[axis], "%c: %" PRId32 " mg", axes[axis], values[axis]);
        } else {
            lv_label_set_text_fmt(labels[axis], "%c: -- mg", axes[axis]);
        }
    }
    switch (sample->state) {
    case ACCEL_VALID:
        lv_label_set_text(status_label, "DA228EC");
        break;
    case ACCEL_INIT_ERROR:
        lv_label_set_text(status_label, "INIT ERROR");
        break;
    case ACCEL_READ_ERROR:
        lv_label_set_text(status_label, "READ ERROR");
        break;
    default:
        lv_label_set_text(status_label, "STARTING");
        break;
    }
}

static bool same_view(const struct accel_sample *first, const struct accel_sample *second)
{
    return first->state == second->state &&
           (first->state != ACCEL_VALID ||
            (first->mg.x == second->mg.x && first->mg.y == second->mg.y &&
             first->mg.z == second->mg.z));
}

static void display_thread(void *unused1, void *unused2, void *unused3)
{
    ARG_UNUSED(unused1);
    ARG_UNUSED(unused2);
    ARG_UNUSED(unused3);

    const int startup = panel_start();

    if (startup != 0) {
        LOG_ERR("LCD 初始化失败: %d", startup);
        return;
    }
    lv_disp_t *display = start_ui();

    if (display == NULL) {
        LOG_ERR("LVGL 显示注册失败");
        (void)liot_lcd_close(panel);
        (void)regulator_disable(lcd_supply);
        return;
    }
    struct accel_sample previous = {0};
    bool rendered = false;
    bool failed = false;
    bool first_frame = true;
    int64_t maximum_age = 0;
    uint32_t frames = 0;

    for (;;) {
        struct accel_sample sample;

        accel_snapshot(&sample);
        if (!rendered || !same_view(&sample, &previous)) {
            show_sample(&sample);
            flush_error = 0;
            if (failed) {
                lv_obj_invalidate(lv_disp_get_scr_act(display));
            }
            lv_refr_now(display);
            if (flush_error != 0 && !failed) {
                LOG_ERR("LCD 刷新失败: %d", flush_error);
            }
            failed = flush_error != 0;
            rendered = !failed;
            previous = sample;
            if (rendered && first_frame) {
                LOG_INF("LCD 三轴页首帧提交成功");
                first_frame = false;
            }
            if (rendered && sample.state == ACCEL_VALID) {
                const int64_t age = k_uptime_get() - sample.captured_ms;

                maximum_age = MAX(age, maximum_age);
                if (++frames == 100) {
                    LOG_INF("LCD 100 次更新的最大样本时延 %lld ms", (long long)maximum_age);
                    frames = 0;
                    maximum_age = 0;
                }
            }
        }
        k_msleep(DISPLAY_POLL_MS);
    }
}

K_THREAD_DEFINE(accel_display_thread, 6144, display_thread, NULL, NULL, NULL, 7, 0, 0);
