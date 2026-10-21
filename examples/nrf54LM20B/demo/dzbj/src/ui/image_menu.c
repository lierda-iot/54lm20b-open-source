#include "image_menu.h"
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(image_menu, LOG_LEVEL_INF);

LV_IMG_DECLARE(_baji_360x360);
LV_IMG_DECLARE(_attitude_360x360);
LV_IMG_DECLARE(_salary_360x360);
LV_IMG_DECLARE(_positioning_360x360);
LV_IMG_DECLARE(_mp3_360x360);

static const struct {
    const char *name;
    const lv_img_dsc_t *image;
} items[] = {
    {"BAJI", &_baji_360x360},
    {"ATTITUDE", &_attitude_360x360},
    {"SALARY", &_salary_360x360},
    {"LOCATION", &_positioning_360x360},
    {"MUSIC", &_mp3_360x360},
};

#define MENU_COUNT (sizeof(items) / sizeof(items[0]))

static lv_obj_t *menu_image, *incoming_image, *menu_caption, *menu_screen;
static bool transitioning;
static int slide_direction;
static unsigned menu_index;
static void (*return_home)(void);

static void update_caption(void)
{
    lv_label_set_text_fmt(menu_caption, "%u/%u  %s", menu_index + 1,
                          (unsigned)MENU_COUNT, items[menu_index].name);
    LOG_INF("Image menu: %u/%u %s", menu_index + 1,
            (unsigned)MENU_COUNT, items[menu_index].name);
}

static void push_frame(void *unused, int32_t offset)
{
    (void)unused;
    lv_obj_set_x(menu_image, -slide_direction * offset);
    lv_obj_set_x(incoming_image, slide_direction * (360 - offset));
}

static void push_finished(lv_anim_t *animation)
{
    (void)animation;
    lv_obj_add_flag(menu_image, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *old_image = menu_image;
    menu_image = incoming_image;
    incoming_image = old_image;
    lv_obj_set_pos(menu_image, 0, 0);
    transitioning = false;
}

static void select_image(int step)
{
    if (transitioning) { return; }
    menu_index = ((int)menu_index + (int)MENU_COUNT + step) % MENU_COUNT;
    slide_direction = step > 0 ? 1 : -1;
    lv_img_set_src(incoming_image, items[menu_index].image);
    lv_obj_set_pos(incoming_image, slide_direction * 360, 0);
    lv_obj_clear_flag(incoming_image, LV_OBJ_FLAG_HIDDEN);
    transitioning = true;
    update_caption();
    lv_anim_t animation;
    lv_anim_init(&animation);
    lv_anim_set_var(&animation, menu_screen);
    lv_anim_set_exec_cb(&animation, push_frame);
    lv_anim_set_values(&animation, 0, 360);
    lv_anim_set_time(&animation, CONFIG_APP_IMAGE_MENU_TRANSITION_MS);
    lv_anim_set_path_cb(&animation, lv_anim_path_ease_in_out);
    lv_anim_set_ready_cb(&animation, push_finished);
    lv_anim_start(&animation);
}

static void autoplay(lv_timer_t *timer)
{
    (void)timer;
    if (lv_scr_act() == menu_screen) { select_image(1); }
}

static void next_clicked(lv_event_t *event)
{
    (void)event;
    select_image(1);
}

static void previous_clicked(lv_event_t *event)
{
    (void)event;
    select_image(-1);
}

static void home_clicked(lv_event_t *event)
{
    (void)event;
    if (return_home) { return_home(); }
}

static void gesture(lv_event_t *event)
{
    lv_indev_t *indev = lv_indev_get_act();
    if (!indev) { return; }
    lv_dir_t dir = lv_indev_get_gesture_dir(indev);
    if (dir != LV_DIR_LEFT && dir != LV_DIR_RIGHT) { return; }
    select_image(dir == LV_DIR_LEFT ? 1 : -1);
    /* One page per gesture, even if the finger remains on the screen. */
    lv_indev_wait_release(indev);
    lv_event_stop_bubbling(event);
}

static void menu_button(lv_obj_t *parent, const char *text, int x, int width,
                         lv_event_cb_t callback)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_pos(btn, x, 286);
    lv_obj_set_size(btn, width, 40);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x102030), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_90, 0);
    lv_obj_set_style_text_color(btn, lv_color_white(), 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_transition(btn, NULL, LV_PART_MAIN);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(btn, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_obj_center(label);
}

void image_menu_create(lv_obj_t *parent, void (*on_home)(void))
{
    return_home = on_home;
    menu_index = 0;
    transitioning = false;
    menu_screen = parent;
    menu_image = lv_img_create(parent);
    lv_obj_clear_flag(menu_image, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(menu_image, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_img_set_src(menu_image, items[0].image);
    lv_obj_set_pos(menu_image, 0, 0);
    incoming_image = lv_img_create(parent);
    lv_obj_clear_flag(incoming_image, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(incoming_image, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_GESTURE_BUBBLE);

    menu_caption = lv_label_create(parent);
    lv_obj_set_width(menu_caption, 220);
    lv_obj_set_style_text_align(menu_caption, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(menu_caption, lv_color_white(), 0);
    lv_obj_set_style_bg_color(menu_caption, lv_color_hex(0x102030), 0);
    lv_obj_set_style_bg_opa(menu_caption, LV_OPA_90, 0);
    lv_obj_set_style_pad_all(menu_caption, 5, 0);
    lv_obj_align(menu_caption, LV_ALIGN_TOP_MID, 0, 38);
    if (!image_menu_autoplay_enabled()) {
        menu_button(parent, "Prev", 68, 64, previous_clicked);
        menu_button(parent, "Home", 140, 80, home_clicked);
        menu_button(parent, "Next", 228, 64, next_clicked);
        lv_obj_add_event_cb(parent, gesture, LV_EVENT_GESTURE, NULL);
    } else {
        lv_timer_create(autoplay, CONFIG_APP_IMAGE_MENU_INTERVAL_MS, NULL);
    }
    update_caption();
}
