#include "user_main.h"
#include "lcd_board.h"
#include "bl6178.h"
#include "nine_point.h"
#include "sdk_lvgl.h"
#include "trial_ui.h"
#include "lvgl.h"
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

BUILD_ASSERT(DISP_HOR_RES == 360 && DISP_VER_RES == 360,
             "Nine-point targets require the 360x360 panel");
static struct nine_test test;
static lv_obj_t *test_screen, *target_dots[NINE_POINT_COUNT];
static lv_obj_t *title, *instruction, *reading;
static lv_indev_drv_t touch_driver;
static bool clock_visible, pointer_pressed;
static uint32_t completed_ms, faults_seen;
static bool wait_for_release;

static lv_obj_t *center_label(lv_obj_t *parent, const char *text, int y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_width(label, 290);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, y);
    lv_label_set_text(label, text);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
    return label;
}
static void show_target(void)
{
    lv_label_set_text_fmt(title, "TOUCH TEST  %u / 9", test.index + 1);
    lv_obj_set_style_bg_color(target_dots[test.index], lv_color_hex(0xFFCC33), 0);
    printk("[9PT] target %u/9: x=%d y=%d; hold then lift\n", test.index + 1,
           nine_targets[test.index].x, nine_targets[test.index].y);
}
static void create_test_screen(void)
{
    test_screen = lv_obj_create(NULL);
    lv_obj_clear_flag(test_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(test_screen, lv_color_hex(0x101E2A), 0);
    lv_obj_set_style_text_color(test_screen, lv_color_hex(0xEAF1F5), 0);
    lv_obj_set_style_pad_all(test_screen, 0, 0);
    lv_obj_set_style_border_width(test_screen, 0, 0);
    title = center_label(test_screen, "TOUCH TEST", 30);
    for (unsigned i = 0; i < NINE_POINT_COUNT; ++i) {
        lv_obj_t *dot = lv_obj_create(test_screen);
        target_dots[i] = dot;
        lv_obj_remove_style_all(dot);
        lv_obj_set_size(dot, 30, 30);
        lv_obj_set_pos(dot, nine_targets[i].x - 15, nine_targets[i].y - 15);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, lv_color_hex(0x365168), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *number = lv_label_create(dot);
        lv_label_set_text_fmt(number, "%u", i + 1);
        lv_obj_set_style_text_color(number, lv_color_black(), 0);
        lv_obj_center(number);
    }
    instruction = center_label(test_screen, "Hold yellow dot, then lift", 303);
    reading = center_label(test_screen, "Raw coordinates; no calibration", 323);
    lv_obj_set_style_text_font(reading, &lv_font_montserrat_12, 0);
    lv_scr_load(test_screen);
    show_target();
    lv_refr_now(NULL);
}
static void update_test(const struct bl6178_sample *sample)
{
    if (test.index == NINE_POINT_COUNT) return;
    unsigned index = test.index;
    uint32_t now = k_uptime_get_32();
    enum nine_event event = nine_feed(&test, sample->pressed,
                                      sample->point.x, sample->point.y, now);
    if (event == NINE_NONE) return;
    const struct nine_result *r = &test.last;
    printk("[9PT] %u/9 %s target=(%d,%d) mean=(%d,%d) delta=(%d,%d) jitter=(%u,%u) samples=%u hold=%u ms\n",
           index + 1, event == NINE_PASS ? "PASS" : "RETRY",
           nine_targets[index].x, nine_targets[index].y,
           r->point.x, r->point.y, r->dx, r->dy,
           r->span_x, r->span_y, r->samples, r->duration_ms);
    lv_label_set_text_fmt(reading, "X %d Y %d   dX %d dY %d", r->point.x,
                          r->point.y, r->dx, r->dy);
    if (event != NINE_PASS) {
        lv_label_set_text(instruction, event == NINE_SHORT ? "Hold a little longer; retry" :
                          event == NINE_UNSTABLE ? "Finger moved; retry same dot" :
                          event == NINE_INVALID ? "Invalid coordinates; retry" :
                                                  "Off target; retry yellow dot");
        return;
    }
    lv_obj_set_style_bg_color(target_dots[index], lv_color_hex(0x48E1C2), 0);
    if (test.index < NINE_POINT_COUNT) {
        lv_label_set_text(instruction, "Hold yellow dot, then lift");
        show_target();
    } else {
        completed_ms = now;
        lv_label_set_text(title, "9 / 9  PASS");
        lv_label_set_text(instruction, "Opening watch...");
        printk("[9PT] all 9 points passed; entering watch after release\n");
    }
}
static void touch_read(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    ARG_UNUSED(drv);
    struct bl6178_sample sample;
    /* Exactly one input consumer, both during testing and on watch pages. */
    bl6178_read_input(&sample);
    if (!clock_visible) {
        uint32_t faults = bl6178_get_fault_count();
        if (faults != faults_seen) {
            faults_seen = faults;
            nine_cancel(&test);
            wait_for_release = true;
            lv_label_set_text(instruction, "Read error; lift and retry");
            printk("[9PT] input fault; contact cancelled, target not advanced\n");
        }
        if (wait_for_release) {
            if (!sample.pressed) wait_for_release = false;
        } else {
            update_test(&sample);
        }
    }
    pointer_pressed = sample.pressed;
    data->point.x = sample.point.x; data->point.y = sample.point.y;
    data->state = sample.pressed ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
}
static void enter_clock(void)
{
    /* Called outside lv_task_handler, after the ninth release is processed. */
    clock_visible = true;
    trial_ui_init(true);
    lv_obj_del(test_screen);
    test_screen = NULL;
    lv_obj_t *summary = center_label(lv_scr_act(), "9-POINT PASS", 25);
    lv_obj_set_style_text_color(summary, lv_color_hex(0x48E1C2), 0);
    lv_obj_set_style_text_font(summary, &lv_font_montserrat_12, 0);
    for (unsigned i = 0; i < NINE_POINT_COUNT; ++i) {
        const struct nine_result *r = &test.results[i];
        printk("[9PT RESULT] %u target=(%d,%d) actual=(%d,%d) delta=(%d,%d) jitter=(%u,%u)\n",
               i + 1, nine_targets[i].x, nine_targets[i].y,
               r->point.x, r->point.y, r->dx, r->dy, r->span_x, r->span_y);
    }
}
int user_main(void)
{
    printk("badge_lcd: nine-point touch test -> LVGL watch\n");
    lv_init();
    int rc = board_lcd_init();
    if (rc) { printk("[9PT] LCD init failed: %d\n", rc); return rc; }
    sdk_lvgl_display_register();
    nine_init(&test, (struct nine_limits){
        CONFIG_BADGE_TOUCH_TOLERANCE_PX, CONFIG_BADGE_TOUCH_JITTER_PX,
        CONFIG_BADGE_TOUCH_HOLD_MS,
    });
    create_test_screen();
    rc = bl6178_init();
    if (rc) {
        lv_label_set_text(title, "TOUCH INIT FAILED");
        lv_label_set_text(instruction, "Check power and 1.8V I/O");
        lv_label_set_text_fmt(reading, "Error %d; reset board to retry", rc);
        printk("[9PT] touch init failed=%d; test not passed\n", rc);
    } else {
        faults_seen = bl6178_get_fault_count();
        lv_indev_drv_init(&touch_driver);
        touch_driver.type = LV_INDEV_TYPE_POINTER;
        touch_driver.read_cb = touch_read;
        touch_driver.long_press_time = 600;
        touch_driver.gesture_limit = 40;
        touch_driver.gesture_min_velocity = 1;
        lv_indev_drv_register(&touch_driver);
    }
    for (;;) {
        lv_task_handler();
        if (!clock_visible && !pointer_pressed && !wait_for_release &&
            test.index == NINE_POINT_COUNT &&
            (uint32_t)(k_uptime_get_32() - completed_ms) >= 1000)
            enter_clock();
        k_msleep(5);
    }
}
