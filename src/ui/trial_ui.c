#include "trial_ui.h"

#if defined(CONFIG_APP_LVGL_TRIAL) && CONFIG_APP_LVGL_TRIAL

#include <stdint.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include "lvgl.h"
#include "display/gc9b72.h"
#include "touch/bl6178.h"

LOG_MODULE_REGISTER(trial_ui, LOG_LEVEL_INF);

enum trial_page { PAGE_HOME, PAGE_TOUCH, PAGE_SETTINGS, PAGE_COUNT };

static lv_obj_t *pages[PAGE_COUNT];
static enum trial_page active_page;
static lv_obj_t *uptime_label, *touch_state, *touch_coords, *touch_counts;
static lv_obj_t *tap_label, *marker, *brightness_slider, *brightness_label;
static lv_obj_t *brightness_result;
static uint32_t taps;
static bool touch_ready;

static lv_obj_t *label(lv_obj_t *parent, const char *text, int y)
{
    lv_obj_t *obj = lv_label_create(parent);

    lv_label_set_text(obj, text);
    lv_obj_set_width(obj, 250);
    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(obj, LV_ALIGN_TOP_MID, 0, y);
    return obj;
}

static lv_obj_t *button(lv_obj_t *parent, const char *text,
                        int x, int y, int width, lv_event_cb_t cb,
                        uintptr_t argument)
{
    lv_obj_t *obj = lv_btn_create(parent);

    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, width, 44);
    lv_obj_set_style_radius(obj, 14, 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0x235986), 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
    lv_obj_t *caption = lv_label_create(obj);
    lv_label_set_text(caption, text);
    lv_obj_center(caption);
    lv_obj_add_event_cb(obj, cb, LV_EVENT_CLICKED, (void *)argument);
    return obj;
}

static void show_page(enum trial_page page)
{
    active_page = page;
    lv_obj_add_flag(marker, LV_OBJ_FLAG_HIDDEN);
    lv_scr_load(pages[page]);
    LOG_INF("Trial page: %s", page == PAGE_HOME ? "home" :
            page == PAGE_TOUCH ? "touch" : "settings");
}

static void navigate(lv_event_t *event)
{
    show_page((enum trial_page)(uintptr_t)lv_event_get_user_data(event));
}

static void count_tap(lv_event_t *event)
{
    (void)event;
    ++taps;
    lv_label_set_text_fmt(tap_label, "Button clicks: %u", (unsigned int)taps);
    LOG_INF("Trial button clicks: %u", (unsigned int)taps);
}

static void apply_brightness(int percent)
{
    int ret = gc9b72_set_brightness((uint8_t)percent);
    uint8_t applied = gc9b72_get_brightness();

    lv_label_set_text_fmt(brightness_label, "%u%%", applied);
    lv_slider_set_value(brightness_slider, applied, LV_ANIM_OFF);
    if (ret < 0) {
        lv_label_set_text(brightness_result, "PWM update failed");
        LOG_ERR("Trial brightness %d%% failed: %d", percent, ret);
    } else {
        lv_label_set_text(brightness_result, "Brightness applied");
        LOG_INF("Trial brightness: %u%%", applied);
    }
}

static void brightness_changed(lv_event_t *event)
{
    int percent = lv_slider_get_value(lv_event_get_target(event));

    if (percent != gc9b72_get_brightness()) {
        apply_brightness(percent);
    }
}

static void brightness_preset(lv_event_t *event)
{
    apply_brightness((int)(uintptr_t)lv_event_get_user_data(event));
}

static void refresh_status(lv_timer_t *timer)
{
    (void)timer;
    static uint32_t last_seconds = UINT32_MAX;
    uint32_t seconds = k_uptime_get_32() / 1000U;

    if (active_page == PAGE_HOME && seconds != last_seconds) {
        lv_label_set_text_fmt(uptime_label, "Uptime %u s", (unsigned int)seconds);
        last_seconds = seconds;
    }
    if (active_page != PAGE_TOUCH) {
        return;
    }

    struct bl6178_input_status input;
    bl6178_get_input_status(&input);
    /* Avoid invalidating unchanged labels on every 50ms timer tick. */
    static struct bl6178_input_status previous;
    static bool first = true;

    if (first || input.pressed != previous.pressed) {
        lv_label_set_text(touch_state, !touch_ready ? "Touch input unavailable" :
                          input.pressed ? "PRESSED" : "RELEASED");
    }
    if (first || input.point.x != previous.point.x || input.point.y != previous.point.y) {
        lv_label_set_text_fmt(touch_coords, "X %d   Y %d", input.point.x, input.point.y);
    }
    if (first || input.presses != previous.presses || input.releases != previous.releases) {
        lv_label_set_text_fmt(touch_counts, "Down %u   Up %u",
                             (unsigned int)input.presses, (unsigned int)input.releases);
    }
    if (input.pressed && touch_ready) {
        lv_obj_set_pos(marker, input.point.x - 7, input.point.y - 7);
        lv_obj_clear_flag(marker, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(marker, LV_OBJ_FLAG_HIDDEN);
    }
    previous = input;
    first = false;
}

void trial_ui_init(bool touch_available)
{
    touch_ready = touch_available;
    for (int i = 0; i < PAGE_COUNT; ++i) {
        pages[i] = lv_obj_create(NULL);
        lv_obj_clear_flag(pages[i], LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(pages[i], lv_color_hex(0x101E2A), 0);
        lv_obj_set_style_text_color(pages[i], lv_color_hex(0xEAF1F5), 0);
        lv_obj_set_style_pad_all(pages[i], 0, 0);
        lv_obj_set_style_border_width(pages[i], 0, 0);
    }

    lv_obj_t *home = pages[PAGE_HOME];
    label(home, "LVGL TRIAL", 54);
    label(home, "Touch / Pages / Backlight", 86);
    label(home, "360 x 360", 116);
    label(home, touch_ready ? "Touch input enabled" : "Touch input unavailable", 146);
    button(home, "Touch test", 70, 184, 220, navigate, PAGE_TOUCH);
    button(home, "Brightness", 70, 242, 220, navigate, PAGE_SETTINGS);
    uptime_label = label(home, "Uptime", 305);

    lv_obj_t *touch = pages[PAGE_TOUCH];
    label(touch, "TOUCH TEST", 45);
    touch_state = label(touch, "RELEASED", 83);
    touch_coords = label(touch, "X 0   Y 0", 115);
    touch_counts = label(touch, "Down 0   Up 0", 145);
    label(touch, "Drag to see the touch dot", 175);
    tap_label = label(touch, "Button clicks: 0", 203);
    button(touch, "Tap to count", 90, 230, 180, count_tap, 0);
    button(touch, "Back", 120, 287, 120, navigate, PAGE_HOME);

    lv_obj_t *settings = pages[PAGE_SETTINGS];
    label(settings, "BRIGHTNESS", 48);
    brightness_label = label(settings, "", 85);
    lv_obj_set_style_text_font(brightness_label, &lv_font_montserrat_48, 0);
    lv_label_set_text_fmt(brightness_label, "%u%%", gc9b72_get_brightness());
    label(settings, "Slide to adjust", 150);
    brightness_slider = lv_slider_create(settings);
    lv_obj_set_pos(brightness_slider, 70, 188);
    lv_obj_set_size(brightness_slider, 220, 14);
    lv_obj_set_ext_click_area(brightness_slider, 18);
    lv_slider_set_range(brightness_slider, 10, 100);
    lv_slider_set_value(brightness_slider, gc9b72_get_brightness(), LV_ANIM_OFF);
    lv_obj_add_event_cb(brightness_slider, brightness_changed, LV_EVENT_VALUE_CHANGED, NULL);
    button(settings, "10%", 64, 223, 68, brightness_preset, 10);
    button(settings, "50%", 146, 223, 68, brightness_preset, 50);
    button(settings, "100%", 228, 223, 68, brightness_preset, 100);
    brightness_result = label(settings, "", 273);
    button(settings, "Back", 120, 296, 120, navigate, PAGE_HOME);

    marker = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(marker);
    lv_obj_set_size(marker, 14, 14);
    lv_obj_set_style_radius(marker, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(marker, lv_color_hex(0x48E1C2), 0);
    lv_obj_set_style_bg_opa(marker, LV_OPA_COVER, 0);
    lv_obj_clear_flag(marker, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(marker, LV_OBJ_FLAG_HIDDEN);
    show_page(PAGE_HOME);
    lv_timer_create(refresh_status, 50, NULL);
}

#endif
