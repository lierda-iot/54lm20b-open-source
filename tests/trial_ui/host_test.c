/* Exercise real LVGL objects/events with hardware input and PWM stubbed. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ui/trial_ui.c"

uint32_t host_ticks;
static uint8_t applied_duty = 95;
static bool pwm_fail;
static struct bl6178_input_status simulated_input;

uint8_t gc9b72_get_brightness(void) { return applied_duty; }
int gc9b72_set_brightness(uint8_t value)
{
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
    trial_ui_init(true);
    assert(lv_scr_act() == pages[PAGE_HOME]);
    screenshot(argv[1], "home");

    /* Home navigation is wired through the actual button callback. */
    lv_event_send(lv_obj_get_child(pages[PAGE_HOME], 4), LV_EVENT_CLICKED, NULL);
    assert(lv_scr_act() == pages[PAGE_TOUCH]);
    simulated_input.point = (lv_point_t){120, 150};
    simulated_input.pressed = true;
    simulated_input.presses = 1;
    refresh_status(NULL);
    assert(!strcmp(lv_label_get_text(touch_state), "PRESSED"));
    assert(!strcmp(lv_label_get_text(touch_coords), "X 120   Y 150"));
    assert(!lv_obj_has_flag(marker, LV_OBJ_FLAG_HIDDEN));
    lv_event_send(lv_obj_get_child(pages[PAGE_TOUCH], 6), LV_EVENT_CLICKED, NULL);
    assert(taps == 1);
    screenshot(argv[1], "touch");
    simulated_input.pressed = false;
    simulated_input.releases = 1;
    refresh_status(NULL);
    assert(!strcmp(lv_label_get_text(touch_state), "RELEASED"));
    assert(lv_obj_has_flag(marker, LV_OBJ_FLAG_HIDDEN));
    lv_event_send(lv_obj_get_child(pages[PAGE_TOUCH], 7), LV_EVENT_CLICKED, NULL);
    assert(lv_scr_act() == pages[PAGE_HOME]);

    lv_event_send(lv_obj_get_child(pages[PAGE_HOME], 5), LV_EVENT_CLICKED, NULL);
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
    lv_event_send(lv_obj_get_child(pages[PAGE_SETTINGS], 5), LV_EVENT_CLICKED, NULL);
    assert(applied_duty == 50);
    screenshot(argv[1], "brightness");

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
    puts("PASS: navigation, touch state/marker, click count, PWM rollback/preset, page reuse");
    return 0;
}
