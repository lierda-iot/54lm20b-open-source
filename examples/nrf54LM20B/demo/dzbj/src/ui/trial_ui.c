#include "trial_ui.h"

#if defined(CONFIG_APP_LVGL_TRIAL) && CONFIG_APP_LVGL_TRIAL

#include <stdint.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include "lvgl.h"
#include "lcd_board.h"
#include "bl6178.h"
#include "watch_clock.h"
#include "image_menu.h"

LOG_MODULE_REGISTER(trial_ui, LOG_LEVEL_INF);

enum trial_page { PAGE_HOME, PAGE_TOUCH, PAGE_SETTINGS, PAGE_TIME, PAGE_MENU, PAGE_COUNT };

static lv_obj_t *pages[PAGE_COUNT];
static enum trial_page active_page;
static lv_obj_t *touch_state, *touch_coords, *touch_counts;
static lv_obj_t *clock_time, *clock_seconds, *clock_date, *clock_weekday;
static lv_obj_t *clock_fields[5], *clock_error, *boot_screen;
static lv_obj_t *tap_label, *marker, *brightness_slider, *brightness_label;
static lv_obj_t *brightness_result;
static uint32_t taps;
static bool touch_ready;
static void refresh_clock(void);
static void seed_clock_editor(void);

LV_IMG_DECLARE(_watch_360x360);

void trial_ui_show_boot_image(void)
{
    boot_screen = lv_obj_create(NULL);
    lv_obj_clear_flag(boot_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(boot_screen, lv_color_black(), 0);
    lv_obj_set_style_pad_all(boot_screen, 0, 0);
    lv_obj_set_style_border_width(boot_screen, 0, 0);
    lv_obj_t *image = lv_img_create(boot_screen);
    lv_img_set_src(image, &_watch_360x360);
    lv_obj_center(image);
    lv_scr_load(boot_screen);
    /* Synchronous display flush: actually show the image before probing touch. */
    lv_refr_now(NULL);
    LOG_INF("Boot image displayed");
}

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
    lv_obj_set_style_transition(obj, NULL, LV_PART_MAIN);
    lv_obj_t *caption = lv_label_create(obj);
    lv_label_set_text(caption, text);
    lv_obj_center(caption);
    lv_obj_add_event_cb(obj, cb, LV_EVENT_CLICKED, (void *)argument);
    return obj;
}

static void show_page(enum trial_page page)
{
    active_page = page;
    if (page == PAGE_HOME) {
        refresh_clock();
    } else if (page == PAGE_TIME) {
        seed_clock_editor();
    }
    lv_obj_add_flag(marker, LV_OBJ_FLAG_HIDDEN);
    lv_scr_load(pages[page]);
    LOG_INF("Trial page: %s", page == PAGE_HOME ? "watch" :
            page == PAGE_TOUCH ? "touch" : page == PAGE_TIME ? "time" :
            page == PAGE_MENU ? "menu" : "settings");
}

static void menu_home(void)
{
    show_page(PAGE_HOME);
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
    int ret = liot_lcd_set_brightness(board_lcd, (uint8_t)percent);
    uint8_t applied = liot_lcd_get_brightness(board_lcd);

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

    if (percent != liot_lcd_get_brightness(board_lcd)) {
        apply_brightness(percent);
    }
}

static void brightness_preset(lv_event_t *event)
{
    apply_brightness((int)(uintptr_t)lv_event_get_user_data(event));
}

static void refresh_clock(void)
{
    static const char *weekdays[] = {"SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY",
                                     "THURSDAY", "FRIDAY", "SATURDAY"};
    struct watch_datetime now;

    if (!watch_clock_get(&now)) {
        lv_label_set_text(clock_time, "--:--");
        lv_label_set_text(clock_seconds, "--");
        lv_label_set_text(clock_date, "---- / -- / --");
        lv_label_set_text(clock_weekday, "TIME NOT SET");
        return;
    }
    lv_label_set_text_fmt(clock_time, "%02u:%02u", now.hour, now.minute);
    lv_label_set_text_fmt(clock_seconds, "%02u", now.second);
    lv_label_set_text_fmt(clock_date, "%04u / %02u / %02u", now.year, now.month, now.day);
    lv_label_set_text(clock_weekday, weekdays[now.weekday]);
}

static void seed_clock_editor(void)
{
    /* An editor suggestion only; never publish a fabricated wall clock. */
    struct watch_datetime now = {.year = 2026, .month = 1, .day = 1, .hour = 12};
    (void)watch_clock_get(&now);
    if (now.year < 2020 || now.year > 2099) {
        now.year = 2026;
    }
    const unsigned selection[] = {now.year - 2020, now.month - 1, now.day - 1,
                                  now.hour, now.minute};
    for (int i = 0; i < 5; ++i) {
        lv_roller_set_selected(clock_fields[i], selection[i], LV_ANIM_OFF);
    }
    lv_label_set_text(clock_error, "");
}

static void save_clock(lv_event_t *event)
{
    (void)event;
    struct watch_datetime now = {
        .year = 2020 + lv_roller_get_selected(clock_fields[0]),
        .month = 1 + lv_roller_get_selected(clock_fields[1]),
        .day = 1 + lv_roller_get_selected(clock_fields[2]),
        .hour = lv_roller_get_selected(clock_fields[3]),
        .minute = lv_roller_get_selected(clock_fields[4]),
        .second = 0,
    };
    if (!watch_clock_set(&now)) {
        lv_label_set_text(clock_error, "Invalid date: check the day");
        return;
    }
    LOG_INF("Clock set: %04u-%02u-%02u %02u:%02u", now.year, now.month,
            now.day, now.hour, now.minute);
    show_page(PAGE_HOME);
}

static lv_obj_t *clock_roller(lv_obj_t *parent, int first, int last,
                             int x, int y, int width)
{
    char options[420];
    size_t used = 0;
    for (int value = first; value <= last; ++value) {
        used += snprintf(options + used, sizeof(options) - used,
                         value == last ? "%02d" : "%02d\n", value);
    }
    lv_obj_t *roller = lv_roller_create(parent);
    lv_roller_set_options(roller, options, LV_ROLLER_MODE_NORMAL);
    lv_obj_set_pos(roller, x, y);
    lv_obj_set_width(roller, width);
    lv_obj_set_style_bg_color(roller, lv_color_hex(0x172F43), 0);
    lv_obj_set_style_border_width(roller, 0, 0);
    lv_obj_set_style_text_font(roller, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(roller, lv_color_hex(0xEAF1F5), 0);
    lv_obj_set_style_text_line_space(roller, 8, 0);
    lv_obj_set_style_bg_color(roller, lv_color_hex(0x235986), LV_PART_SELECTED);
    /* Avoid queuing settling animations behind synchronous display writes. */
    lv_obj_set_style_anim_time(roller, 0, LV_PART_MAIN);
    lv_roller_set_visible_row_count(roller, 3);
    return roller;
}

static void refresh_status(lv_timer_t *timer)
{
    (void)timer;
    static int64_t last_seconds = -1;
    int64_t seconds = k_uptime_get() / 1000;

    if (active_page == PAGE_HOME && seconds != last_seconds) {
        refresh_clock();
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
    lv_obj_t *brand = label(home, "LIERDA", 48);
    lv_obj_set_style_text_color(brand, lv_color_hex(0x48E1C2), 0);
    clock_time = label(home, "--:--", 85);
    lv_obj_set_style_text_font(clock_time, &lv_font_montserrat_48, 0);
    clock_seconds = label(home, "--", 143);
    lv_obj_set_style_text_color(clock_seconds, lv_color_hex(0x48E1C2), 0);
    clock_date = label(home, "---- / -- / --", 175);
    clock_weekday = label(home, "TIME NOT SET", 204);
    button(home, "Set time", 64, 232, 112, navigate, PAGE_TIME);
    button(home, "Menu", 188, 232, 108, navigate, PAGE_MENU);
    button(home, "Touch", 76, 286, 96, navigate, PAGE_TOUCH);
    button(home, "Light", 188, 286, 96, navigate, PAGE_SETTINGS);
    if (!touch_ready) {
        label(home, "Touch unavailable", 263);
    }

    lv_obj_t *time_page = pages[PAGE_TIME];
    label(time_page, "SET DATE & TIME", 40);
    lv_obj_t *caption = label(time_page, "Year       Month       Day", 73);
    lv_obj_set_style_text_font(caption, &lv_font_montserrat_12, 0);
    clock_fields[0] = clock_roller(time_page, 2020, 2099, 49, 95, 82);
    clock_fields[1] = clock_roller(time_page, 1, 12, 150, 95, 60);
    clock_fields[2] = clock_roller(time_page, 1, 31, 235, 95, 60);
    label(time_page, "Hour          Minute", 173);
    clock_fields[3] = clock_roller(time_page, 0, 23, 100, 196, 70);
    clock_fields[4] = clock_roller(time_page, 0, 59, 190, 196, 70);
    clock_error = label(time_page, "", 265);
    button(time_page, "Apply", 76, 290, 96, save_clock, 0);
    button(time_page, "Cancel", 188, 290, 96, navigate, PAGE_HOME);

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
    lv_label_set_text_fmt(brightness_label, "%u%%", liot_lcd_get_brightness(board_lcd));
    label(settings, "Slide to adjust", 150);
    brightness_slider = lv_slider_create(settings);
    lv_obj_set_pos(brightness_slider, 70, 188);
    lv_obj_set_size(brightness_slider, 220, 14);
    lv_obj_set_ext_click_area(brightness_slider, 18);
    lv_slider_set_range(brightness_slider, 10, 100);
    lv_slider_set_value(brightness_slider, liot_lcd_get_brightness(board_lcd), LV_ANIM_OFF);
    lv_obj_add_event_cb(brightness_slider, brightness_changed, LV_EVENT_VALUE_CHANGED, NULL);
    button(settings, "10%", 64, 223, 68, brightness_preset, 10);
    button(settings, "50%", 146, 223, 68, brightness_preset, 50);
    button(settings, "100%", 228, 223, 68, brightness_preset, 100);
    brightness_result = label(settings, "", 273);
    button(settings, "Back", 120, 296, 120, navigate, PAGE_HOME);

    image_menu_create(pages[PAGE_MENU], menu_home);

    marker = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(marker);
    lv_obj_set_size(marker, 14, 14);
    lv_obj_set_style_radius(marker, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(marker, lv_color_hex(0x48E1C2), 0);
    lv_obj_set_style_bg_opa(marker, LV_OPA_COVER, 0);
    lv_obj_clear_flag(marker, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(marker, LV_OBJ_FLAG_HIDDEN);
    show_page(image_menu_autoplay_enabled() ? PAGE_MENU : PAGE_HOME);
    if (boot_screen) {
        lv_obj_del(boot_screen);
        boot_screen = NULL;
    }
    lv_timer_create(refresh_status, 50, NULL);
}

#endif
