/* Exercise real LVGL objects/events with hardware input and PWM stubbed. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "trial_ui.c"

uint64_t host_ticks;
liot_lcd_handle_t board_lcd;

static lv_indev_data_t pointer_sample;
static void pointer_read(lv_indev_drv_t *driver, lv_indev_data_t *data)
{
    (void)driver;
    *data = pointer_sample;
}

static void pointer_feed(lv_indev_drv_t *driver, int x, bool pressed)
{
    pointer_sample.point = (lv_point_t){x, 180};
    pointer_sample.state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    host_ticks += 30;
    lv_indev_read_timer_cb(driver->read_timer);
}

static uint8_t applied_duty = 95;
static bool pwm_fail;
static struct bl6178_input_status simulated_input;

uint8_t liot_lcd_get_brightness(liot_lcd_handle_t handle) {
    (void)handle; return applied_duty; }
int liot_lcd_set_brightness(liot_lcd_handle_t handle, uint8_t value)
{
    (void)handle;
    if (pwm_fail) return -5;
    applied_duty = value;
    return 0;
}
void bl6178_get_input_status(struct bl6178_input_status *value)
{
    *value = simulated_input;
}

static lv_color_t frame[360 * 360];
static lv_color_t draw_buffer[360 * 40];
static void flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels)
{
    for (int y = area->y1; y <= area->y2; ++y)
        for (int x = area->x1; x <= area->x2; ++x)
            frame[y * 360 + x] = *pixels++;
    lv_disp_flush_ready(driver);
}

static void screenshot(const char *directory, const char *name)
{
    lv_obj_invalidate(lv_scr_act());
    lv_refr_now(NULL);
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s.ppm", directory, name);
    FILE *file = fopen(path, "wb");
    assert(file);
    fprintf(file, "P6\n360 360\n255\n");
    for (unsigned i = 0; i < 360 * 360; ++i) {
        uint16_t c = frame[i].full;
        unsigned char rgb[] = { ((c >> 11) & 31) * 255 / 31,
                                ((c >> 5) & 63) * 255 / 63,
                                (c & 31) * 255 / 31 };
        fwrite(rgb, 1, sizeof(rgb), file);
    }
    fclose(file);
}

static void click_button(lv_obj_t *page, const char *text)
{
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(page); ++i) {
        lv_obj_t *child = lv_obj_get_child(page, i);
        if (lv_obj_check_type(child, &lv_btn_class) &&
            !strcmp(lv_label_get_text(lv_obj_get_child(child, 0)), text)) {
            lv_event_send(child, LV_EVENT_CLICKED, NULL);
            return;
        }
    }
    assert(!"Button not found");
}

static const void *menu_current_source(void)
{
    for (unsigned i = 0; i < 2; ++i) {
        lv_obj_t *obj = lv_obj_get_child(pages[PAGE_MENU], i);
        if (!lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) { return lv_img_get_src(obj); }
    }
    assert(!"No menu image visible");
    return NULL;
}

static void finish_push(void)
{
    host_ticks += CONFIG_APP_IMAGE_MENU_TRANSITION_MS + 1;
    lv_anim_refr_now();
}

static void test_calendar(void)
{
    struct watch_datetime now, start = {
        .year = 2024, .month = 2, .day = 28, .hour = 23, .minute = 59, .second = 59
    };
    assert(watch_clock_set(&start));
    host_ticks += 1000;
    assert(watch_clock_get(&now));
    assert(now.year == 2024 && now.month == 2 && now.day == 29 && now.hour == 0);
    host_ticks += 86400000;
    watch_clock_get(&now);
    assert(now.month == 3 && now.day == 1);
    start = (struct watch_datetime){.year=2026, .month=12, .day=31,
                                    .hour=23, .minute=59, .second=59};
    assert(watch_clock_set(&start));
    host_ticks += 1000;
    watch_clock_get(&now);
    assert(now.year == 2027 && now.month == 1 && now.day == 1 && now.second == 0);
    start = (struct watch_datetime){.year=2100, .month=2, .day=29};
    assert(!watch_clock_set(&start));
    watch_clock_get(&now);
    assert(now.year == 2027 && now.month == 1 && now.day == 1);
    assert(!watch_clock_set(NULL));
    start = (struct watch_datetime){.year=2026, .month=0, .day=1};
    assert(!watch_clock_set(&start));
    start = (struct watch_datetime){.year=2026, .month=1, .day=1, .hour=24};
    assert(!watch_clock_set(&start));
    start = (struct watch_datetime){.year=2000, .month=2, .day=29};
    assert(watch_clock_set(&start));
    start = (struct watch_datetime){.year=2026, .month=1, .day=1};
    assert(watch_clock_set(&start));
    host_ticks += 60ULL * 86400000ULL; /* Beyond the 32-bit tick rollover. */
    watch_clock_get(&now);
    assert(now.year == 2026 && now.month == 3 && now.day == 2);
    assert(now.weekday == 1); /* Monday. */
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    lv_init();
    static lv_disp_draw_buf_t buffer;
    static lv_disp_drv_t display;
    lv_disp_draw_buf_init(&buffer, draw_buffer, NULL, 360 * 40);
    lv_disp_drv_init(&display);
    display.hor_res = display.ver_res = 360;
    display.draw_buf = &buffer;
    display.flush_cb = flush;
    assert(lv_disp_drv_register(&display));
    struct watch_datetime now;
    assert(!watch_clock_get(&now));
    trial_ui_show_boot_image();
    assert(lv_scr_act() == boot_screen);
    screenshot(argv[1], "splash");
    trial_ui_init(true);
    assert(lv_scr_act() == pages[image_menu_autoplay_enabled() ? PAGE_MENU : PAGE_HOME]);
    assert(boot_screen == NULL);
    if (image_menu_autoplay_enabled()) {
        const void *first = menu_current_source();
        lv_timer_t *auto_timer = NULL;
        /* Only the menu's timer has this interval. */
        for (lv_timer_t *timer = lv_timer_get_next(NULL); timer;
             timer = lv_timer_get_next(timer)) {
            if (timer->period == CONFIG_APP_IMAGE_MENU_INTERVAL_MS) { auto_timer = timer; }
        }
        assert(auto_timer);
        for (unsigned i = 0; i < 5; ++i) {
            lv_timer_ready(auto_timer);
            lv_timer_handler();
            host_ticks += CONFIG_APP_IMAGE_MENU_TRANSITION_MS / 2;
            lv_anim_refr_now();
            lv_obj_t *left = lv_obj_get_child(pages[PAGE_MENU], 0);
            lv_obj_t *right = lv_obj_get_child(pages[PAGE_MENU], 1);
            assert(!lv_obj_has_flag(left, LV_OBJ_FLAG_HIDDEN));
            assert(!lv_obj_has_flag(right, LV_OBJ_FLAG_HIDDEN));
            assert(lv_obj_get_x(left) != lv_obj_get_x(right));
            assert(abs(lv_obj_get_x(left) - lv_obj_get_x(right)) == 360);
            if (i == 0) { screenshot(argv[1], "menu_push_midpoint"); }
            finish_push();
        }
        assert(menu_current_source() == first);
        show_page(PAGE_HOME);
        lv_timer_ready(auto_timer);
        lv_timer_handler();
        assert(menu_current_source() == first);
    }
    assert(!strcmp(lv_label_get_text(clock_time), "--:--"));
    screenshot(argv[1], "home");

    if (!image_menu_autoplay_enabled()) {
        /* Use real menu buttons and render all five menu images. */
        click_button(pages[PAGE_HOME], "Menu");
        assert(lv_scr_act() == pages[PAGE_MENU]);
        const void *first_image = menu_current_source();
        unsigned menu_children = lv_obj_get_child_cnt(pages[PAGE_MENU]);
        for (unsigned i = 0; i < 5; ++i) {
            const lv_img_dsc_t *src = menu_current_source();
            assert(src->header.w == 360 && src->header.h == 360);
            char name[24];
            snprintf(name, sizeof(name), "menu_%u", i + 1);
            screenshot(argv[1], name);
            click_button(pages[PAGE_MENU], "Next");
            finish_push();
        }
        assert(menu_current_source() == first_image);
        click_button(pages[PAGE_MENU], "Prev");
        finish_push();
        assert(menu_current_source() != first_image);
        click_button(pages[PAGE_MENU], "Next");
        finish_push();
        assert(menu_current_source() == first_image);
        /* Drive LVGL's actual gesture detector, including wait-for-release. */
        lv_indev_drv_t pointer_driver;
        lv_indev_drv_init(&pointer_driver);
        pointer_driver.type = LV_INDEV_TYPE_POINTER;
        pointer_driver.read_cb = pointer_read;
        assert(lv_indev_drv_register(&pointer_driver));
        pointer_feed(&pointer_driver, 280, true);
        pointer_feed(&pointer_driver, 210, true);
        finish_push();
        const void *swiped_image = menu_current_source();
        assert(swiped_image != first_image);
        pointer_feed(&pointer_driver, 130, true);
        assert(menu_current_source() == swiped_image);
        pointer_feed(&pointer_driver, 130, false);
        pointer_feed(&pointer_driver, 90, true);
        pointer_feed(&pointer_driver, 160, true);
        finish_push();
        assert(menu_current_source() == first_image);
        pointer_feed(&pointer_driver, 160, false);
        assert(lv_obj_get_child_cnt(pages[PAGE_MENU]) == menu_children);
        click_button(pages[PAGE_MENU], "Home");
        assert(lv_scr_act() == pages[PAGE_HOME]);
    }

    /* Home navigation is wired through the actual button callback. */
    click_button(pages[PAGE_HOME], "Touch");
    assert(lv_scr_act() == pages[PAGE_TOUCH]);
    simulated_input.point = (struct bl6178_point){120, 150};
    simulated_input.pressed = true;
    simulated_input.presses = 1;
    refresh_status(NULL);
    assert(!strcmp(lv_label_get_text(touch_state), "PRESSED"));
    assert(!strcmp(lv_label_get_text(touch_coords), "X 120   Y 150"));
    assert(!lv_obj_has_flag(marker, LV_OBJ_FLAG_HIDDEN));
    click_button(pages[PAGE_TOUCH], "Tap to count");
    assert(taps == 1);
    screenshot(argv[1], "touch");
    simulated_input.pressed = false;
    simulated_input.releases = 1;
    refresh_status(NULL);
    assert(!strcmp(lv_label_get_text(touch_state), "RELEASED"));
    assert(lv_obj_has_flag(marker, LV_OBJ_FLAG_HIDDEN));
    click_button(pages[PAGE_TOUCH], "Back");
    assert(lv_scr_act() == pages[PAGE_HOME]);

    click_button(pages[PAGE_HOME], "Light");
    assert(lv_scr_act() == pages[PAGE_SETTINGS]);
    lv_slider_set_value(brightness_slider, 70, LV_ANIM_OFF);
    lv_event_send(brightness_slider, LV_EVENT_VALUE_CHANGED, NULL);
    assert(applied_duty == 70);
    pwm_fail = true;
    lv_slider_set_value(brightness_slider, 40, LV_ANIM_OFF);
    lv_event_send(brightness_slider, LV_EVENT_VALUE_CHANGED, NULL);
    assert(applied_duty == 70 && lv_slider_get_value(brightness_slider) == 70);
    assert(!strcmp(lv_label_get_text(brightness_label), "70%"));
    assert(!strcmp(lv_label_get_text(brightness_result), "PWM update failed"));
    pwm_fail = false;
    click_button(pages[PAGE_SETTINGS], "50%");
    assert(applied_duty == 50);
    screenshot(argv[1], "brightness");

    click_button(pages[PAGE_SETTINGS], "Back");
    click_button(pages[PAGE_HOME], "Set time");
    assert(lv_scr_act() == pages[PAGE_TIME]);
    screenshot(argv[1], "set_time");
    lv_roller_set_selected(clock_fields[0], 6, LV_ANIM_OFF); /* 2026 */
    lv_roller_set_selected(clock_fields[1], 1, LV_ANIM_OFF); /* February */
    lv_roller_set_selected(clock_fields[2], 30, LV_ANIM_OFF); /* invalid 31 */
    click_button(pages[PAGE_TIME], "Apply");
    assert(lv_scr_act() == pages[PAGE_TIME]);
    assert(!watch_clock_get(&now));
    lv_roller_set_selected(clock_fields[1], 9, LV_ANIM_OFF);
    lv_roller_set_selected(clock_fields[2], 14, LV_ANIM_OFF);
    lv_roller_set_selected(clock_fields[3], 9, LV_ANIM_OFF);
    lv_roller_set_selected(clock_fields[4], 41, LV_ANIM_OFF);
    click_button(pages[PAGE_TIME], "Apply");
    assert(lv_scr_act() == pages[PAGE_HOME]);
    assert(!strcmp(lv_label_get_text(clock_time), "09:41"));
    assert(!strcmp(lv_label_get_text(clock_date), "2026 / 10 / 15"));
    assert(!strcmp(lv_label_get_text(clock_weekday), "THURSDAY"));
    host_ticks += 2000;
    refresh_status(NULL);
    assert(!strcmp(lv_label_get_text(clock_seconds), "02"));
    screenshot(argv[1], "watch");
    click_button(pages[PAGE_HOME], "Set time");
    click_button(pages[PAGE_TIME], "Cancel");
    assert(lv_scr_act() == pages[PAGE_HOME]);

    uint32_t children = lv_obj_get_child_cnt(pages[PAGE_HOME]);
    for (int i = 0; i < 100; ++i) {
        show_page(PAGE_TOUCH);
        show_page(PAGE_SETTINGS);
        show_page(PAGE_HOME);
    }
    assert(lv_obj_get_child_cnt(pages[PAGE_HOME]) == children);
    touch_ready = false;
    show_page(PAGE_TOUCH);
    /* Trigger a state change to exercise the unavailable status. */
    simulated_input.pressed = true;
    refresh_status(NULL);
    assert(!strcmp(lv_label_get_text(touch_state), "Touch input unavailable"));
    test_calendar();
    puts("PASS: splash, watch, image menus/buttons/gestures, time editor/calendar, navigation, touch, PWM rollback, page reuse");
    return 0;
}
