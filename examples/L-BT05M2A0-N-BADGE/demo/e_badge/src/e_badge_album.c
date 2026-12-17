#include "e_badge_album.h"
#include "e_badge_album_service.h"
#include "e_badge_album_image.h"
#include "e_badge_audio.h"
#include "e_badge_display.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
LV_FONT_DECLARE(e_badge_font_album);
#define E_BADGE_ALBUM_RETURN_MS 2500U
#define E_BADGE_ALBUM_HOLD_SLOP 15
#define E_BADGE_ALBUM_SWIPE_MIN 50
static const uint16_t e_badge_album_empty_pixel;
static const lv_img_dsc_t e_badge_album_empty_image = {
    .header = {.cf = LV_IMG_CF_TRUE_COLOR, .w = 1, .h = 1},
    .data_size = sizeof(e_badge_album_empty_pixel), .data = (const uint8_t *)&e_badge_album_empty_pixel};
static struct
{
    lv_obj_t *root, *image, *message;
    struct eb_album_image source;
    lv_img_dsc_t descriptor;
    struct eb_album_state state;
    void (*leave)(void);
    uint32_t (*fault_count)(void);
    uint32_t faults, serial, retry_at, pressed_at, acked_serial, refresh_before;
    lv_point_t start;
    unsigned index;
    int local_error;
    bool visible, leased, closing, pressed, moved, night, frame_locked;
} e_badge_album;
static uint32_t e_badge_album_bg(void)
{
    return e_badge_album.night ? 0x090617 : 0xfffdf8;
}
static void e_badge_album_hide_image(void)
{
    e_badge_display_album_wait(false);
    lv_obj_add_flag(e_badge_album.image, LV_OBJ_FLAG_HIDDEN);
    lv_img_cache_invalidate_src(&e_badge_album.descriptor);
    lv_img_set_src(e_badge_album.image, &e_badge_album_empty_image);
    e_badge_album.serial = 0;
    e_badge_album.acked_serial = 0;
}
static int e_badge_album_load(unsigned index)
{
    if (e_badge_album.closing) { return -EBUSY; }
    if (!e_badge_album.leased)
    {
        int ret = e_badge_audio_album_begin();
        if (ret) { return ret; }
        e_badge_album.leased = true;
    }
    e_badge_album_hide_image();
    e_badge_album.index = index;
    e_badge_album.local_error = 0;
    lv_obj_clear_flag(e_badge_album.message, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(e_badge_album.message, "加载中");
    int ret = e_badge_album_service_open(index, lv_color_hex(e_badge_album_bg()).full);
    if (ret)
    {
        e_badge_album_service_close(); e_badge_album.closing = true;
    }
    return ret;
}
static void e_badge_album_move(int direction)
{
    if (!e_badge_album.state.count || e_badge_album.closing) { return; }
    unsigned index = (e_badge_album.index + e_badge_album.state.count + direction) % e_badge_album.state.count;
    e_badge_album.local_error = e_badge_album_load(index);
}
static void e_badge_album_event(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING &&
        code != LV_EVENT_RELEASED && code != LV_EVENT_PRESS_LOST) { return; }
    if (!e_badge_album.visible) { return; }
    if (code == LV_EVENT_PRESS_LOST) { e_badge_album.pressed = false; return; }
    lv_indev_t *input = lv_indev_get_act();
    if (!input) { return; }
    lv_point_t point;
    lv_indev_get_point(input, &point);
    if (code == LV_EVENT_PRESSED)
    {
        e_badge_album.faults = e_badge_album.fault_count ? e_badge_album.fault_count() : 0;
        e_badge_album.start = point;
        e_badge_album.pressed_at = lv_tick_get();
        e_badge_album.pressed = true; e_badge_album.moved = false;
        return;
    }
    if (!e_badge_album.pressed) { return; }
    if (e_badge_album.fault_count && e_badge_album.faults != e_badge_album.fault_count())
    {
        e_badge_album.pressed = false;
        return;
    }
    int dx = point.x - e_badge_album.start.x, dy = point.y - e_badge_album.start.y;
    if (abs(dx) > E_BADGE_ALBUM_HOLD_SLOP || abs(dy) > E_BADGE_ALBUM_HOLD_SLOP)
    { e_badge_album.moved = true; }
    if (code == LV_EVENT_PRESSING)
    {
        /* Use fresh touch samples instead of LVGL's global long-press delay.
         * A drag cancels the hold until the next press, even if it moves back. */
        if (!e_badge_album.moved && lv_tick_elaps(e_badge_album.pressed_at) >= E_BADGE_ALBUM_RETURN_MS)
        {
            e_badge_album.pressed = false;
            e_badge_album_hide_image(); e_badge_album.visible = false;
            if (e_badge_album.leased)
            { e_badge_album_service_close(); e_badge_album.closing = true; }
            if (e_badge_album.leave) { e_badge_album.leave(); }
        }
        return;
    }
    if (code == LV_EVENT_RELEASED)
    {
        e_badge_album.pressed = false;
        if (abs(dx) >= E_BADGE_ALBUM_SWIPE_MIN && abs(dx) > abs(dy) * 3 / 2)
        { e_badge_album_move(dx < 0 ? 1 : -1); }
    }
}
static lv_obj_t *e_badge_album_label(const char *text, int y, const lv_font_t *font)
{
    lv_obj_t *label = lv_label_create(e_badge_album.root);
    lv_obj_set_width(label, 260); lv_obj_set_pos(label, 50, y);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(label, font, 0); lv_label_set_text(label, text);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
    return label;
}
lv_obj_t *e_badge_album_create(lv_obj_t *parent, void (*leave)(void), uint32_t (*fault_count)(void))
{
    if (e_badge_album_image_init()) { return NULL; }
    e_badge_album.leave = leave; e_badge_album.fault_count = fault_count;
    e_badge_album.root = lv_obj_create(parent); lv_obj_remove_style_all(e_badge_album.root);
    lv_obj_set_size(e_badge_album.root, 360, 360);
    lv_obj_add_flag(e_badge_album.root, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(e_badge_album.root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(e_badge_album.root, e_badge_album_event, LV_EVENT_ALL, NULL);
    e_badge_album.image = lv_img_create(e_badge_album.root);
    lv_obj_clear_flag(e_badge_album.image, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(e_badge_album.image, LV_OBJ_FLAG_HIDDEN);
    e_badge_album.message = e_badge_album_label("相册为空\n请通过 USB 导入图片", 146, &e_badge_font_album);
    e_badge_album_set_theme(false);
    return e_badge_album.root;
}
void e_badge_album_set_theme(bool night)
{
    e_badge_album.night = night;
    if (!e_badge_album.root) { return; }
    lv_color_t ink = lv_color_hex(night ? 0xf5f3ff : 0x161823);
    lv_obj_set_style_bg_color(e_badge_album.root, lv_color_hex(e_badge_album_bg()), 0);
    lv_obj_set_style_bg_opa(e_badge_album.root, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(e_badge_album.message, ink, 0);
}
void e_badge_album_open(void)
{
    e_badge_album.visible = true; e_badge_album.index = 0;
    e_badge_album.retry_at = 0; e_badge_album.local_error = 0;
    e_badge_album.pressed = false;
}
void e_badge_album_poll(uint32_t now)
{
    /* Single canvas: the worker cannot overwrite pixels until LVGL has finished
     * all scanline reads and the synchronous LCD transfer in this iteration. */
    e_badge_album_frame_lock(); e_badge_album.frame_locked = true;
    e_badge_album_snapshot(&e_badge_album.state);
    struct eb_album_state *s = &e_badge_album.state;
    if (e_badge_album.closing && s->closed)
    { e_badge_album.closing = false; e_badge_album.leased = false; }
    if (!e_badge_album.visible) { e_badge_display_album_wait(false); return; }
    if (!e_badge_album.leased && !e_badge_album.closing && s->ready && s->count &&
        (int32_t)(now - e_badge_album.retry_at) >= 0)
    {
        e_badge_album.local_error = e_badge_album_load(e_badge_album.index % s->count);
        e_badge_album.retry_at = now + 250;
        return;
    }
    if (s->frame.pixels && s->serial != e_badge_album.serial && !s->error && !e_badge_album.closing)
    {
        /* A single canvas can be decoded ahead while the LCD retains the old
         * picture. Block all physical refreshes until the absolute due time. */
        /* The canvas mutex may have waited for decoding; use a fresh tick. */
        if ((int32_t)(lv_tick_get() - (uint32_t)s->present_at_ms) < 0)
        { e_badge_display_album_wait(true); return; }
        e_badge_display_album_wait(false);
        if (s->frame.format == EB_ALBUM_DELTA && s->frame.index > 1 && e_badge_album.serial)
        {
            /* Reassigning the LVGL source invalidates the entire object. The
             * line decoder already points to this same locked canvas. */
            e_badge_album.source.frame = s->frame;
            if (!s->frame.dirty_count)
            {
                e_badge_album.serial = e_badge_album.acked_serial = s->serial;
                e_badge_album_frame_ack(s->serial, 0);
                return;
            }
            lv_area_t bounds;
            lv_obj_get_coords(e_badge_album.image, &bounds);
            for (unsigned i = 0; i < s->frame.dirty_count; ++i)
            {
                const struct eb_album_rect *r = &s->frame.dirty[i];
                lv_area_t area = {.x1 = bounds.x1 + r->x, .y1 = bounds.y1 + r->y};
                area.x2 = area.x1 + r->width - 1;
                area.y2 = area.y1 + r->height - 1;
                lv_obj_invalidate_area(e_badge_album.image, &area);
            }
        }
        else
        {
            lv_img_cache_invalidate_src(&e_badge_album.descriptor);
            e_badge_album.source = (struct eb_album_image){.magic = EB_ALBUM_IMAGE_MAGIC, .frame = s->frame};
            e_badge_album.descriptor = (lv_img_dsc_t){.header = {.cf = LV_IMG_CF_RAW,
                .w = s->frame.width, .h = s->frame.height},
                .data_size = sizeof(e_badge_album.source), .data = (const uint8_t *)&e_badge_album.source};
            lv_img_set_src(e_badge_album.image, &e_badge_album.descriptor);
            lv_obj_set_pos(e_badge_album.image, (360 - s->frame.width) / 2, (360 - s->frame.height) / 2);
            lv_obj_clear_flag(e_badge_album.image, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(e_badge_album.message, LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(e_badge_album.image);
        }
        e_badge_album.serial = s->serial;
        e_badge_album.refresh_before = e_badge_display_refresh_count();
        lv_refr_now(NULL);
    }
    else if (e_badge_album.serial && e_badge_album.acked_serial != e_badge_album.serial && !s->error)
    {
        /* Retry a failed refresh without allowing the decoder to overwrite it. */
        lv_obj_invalidate(e_badge_album.image); lv_refr_now(NULL);
    }
    int error = e_badge_album.local_error ? e_badge_album.local_error : s->error;
    if (error && e_badge_album.serial) { e_badge_album_hide_image(); }
    if (error || !s->count)
    {
        e_badge_display_album_wait(false);
        char text[100];
        if (error == -EBUSY) { snprintf(text, sizeof(text), "请先退出音频功能"); }
        else if (error) { snprintf(text, sizeof(text), "图片读取失败 (%d)", error); }
        else { snprintf(text, sizeof(text), s->ready ? "相册为空\n请通过 USB 导入图片" : "准备中"); }
        if (strcmp(lv_label_get_text(e_badge_album.message), text)) { lv_label_set_text(e_badge_album.message, text); }
        lv_obj_clear_flag(e_badge_album.message, LV_OBJ_FLAG_HIDDEN);
    }
}
void e_badge_album_render_done(void)
{
    if (e_badge_album.visible && e_badge_album.serial && e_badge_album.serial != e_badge_album.acked_serial &&
        e_badge_display_refresh_count() != e_badge_album.refresh_before)
    {
        e_badge_album_frame_ack(e_badge_album.serial, e_badge_display_refresh_time_us());
        e_badge_album.acked_serial = e_badge_album.serial;
    }
    if (e_badge_album.frame_locked)
    { e_badge_album.frame_locked = false; e_badge_album_frame_unlock(); }
}
