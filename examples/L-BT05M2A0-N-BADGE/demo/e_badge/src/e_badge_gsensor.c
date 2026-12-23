#include "e_badge_gsensor.h"
#include "gsensor/gsensor_motion.h"
#include <stdlib.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(badge_gsensor, LOG_LEVEL_INF);
LV_FONT_DECLARE(e_badge_font_gsensor);

enum { CX = 180, CY = 171, SAMPLE_MS = 20, RETRY_MS = 1000 };

struct colors {
    uint32_t ink, line, field, grid, aim, mint, green, blue, pink, gold, shadow;
};
static const struct colors day_colors = {
    0x161823, 0x303446, 0xf0fbf7, 0xbcded6, 0x689b94, 0xd9f9ee,
    0x00c48c, 0x0075e3, 0xff4d8d, 0xffb800, 0x161823
};
static const struct colors night_colors = {
    0xf5f3ff, 0x79d9ef, 0x10152b, 0x304760, 0x6698ae, 0x0e3826,
    0x39ff9e, 0x2e9bff, 0xff4d9e, 0xffd166, 0x00e5ff
};
static const struct colors *pal = &day_colors;
static struct {
    lv_obj_t *page;
    void (*back)(void);
    uint32_t (*faults)(void);
    uint32_t press_faults, next_ms;
    lv_point_t start;
    bool pressed, active, running, error;
    struct gs_motion motion;
    int bx, by;
} ui;

/* Draw directly into LVGL's clipped RGB565 buffer. All coordinates are screen pixels. */
static void box(lv_draw_ctx_t *ctx, int x, int y, int w, int h, int radius,
                uint32_t color, int border)
{
    lv_area_t a = {x, y, x + w - 1, y + h - 1};
    if (!_lv_area_is_on(ctx->clip_area, &a)) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = radius;
    d.bg_color = lv_color_hex(color);
    d.border_width = border;
    d.border_color = lv_color_hex(pal->ink);
    lv_draw_rect(ctx, &d, &a);
}

static void dot(lv_draw_ctx_t *ctx, int x, int y, int r, uint32_t color, int border)
{
    box(ctx, x-r, y-r, r*2+1, r*2+1, LV_RADIUS_CIRCLE, color, border);
}

static void line(lv_draw_ctx_t *ctx, int x, int y, int ex, int ey, int width, uint32_t color)
{
    lv_point_t a = {x, y}, b = {ex, ey};
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = width;
    d.color = lv_color_hex(color);
    d.round_start = d.round_end = 1;
    lv_draw_line(ctx, &d, &a, &b);
}

static void arc(lv_draw_ctx_t *ctx, int x, int y, int radius, int from, int to,
                int width, uint32_t color)
{
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    lv_point_t center = {x, y};
    d.color = lv_color_hex(color);
    d.width = width;
    d.rounded = 1;
    lv_draw_arc(ctx, &d, &center, radius, from, to);
}

static void label(lv_draw_ctx_t *ctx, int x, int y, int width, const char *text, uint32_t color)
{
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = &e_badge_font_gsensor;
    d.color = lv_color_hex(color);
    d.align = LV_TEXT_ALIGN_CENTER;
    lv_area_t area = {x-width/2, y, x+width/2-1, y+d.font->line_height-1};
    lv_draw_label(ctx, &d, &area, text, NULL);
}

static void readout(lv_draw_ctx_t *ctx, int x, int angle)
{
    char buf[12];
    lv_snprintf(buf, sizeof(buf), "%s%d°", angle > 0 ? "+" : "", angle);
    label(ctx, x, 37, 62, ui.motion.valid ? buf : "--", pal->ink);
}

static int offset(int angle, int r)
{
    return (lv_trigo_sin(angle) * r + 16384) >> 15;
}

static void draw_track(lv_draw_ctx_t *ctx)
{
    dot(ctx, CX, CY, 100, pal->field, 0);
    for (int a = 0; a < 360; a += 8) {
        int x = CX + offset(a, 100), y = CY + offset(a+90, 100);
        lv_area_t dash = {x-9, y-9, x+9, y+9};
        if (_lv_area_is_on(ctx->clip_area, &dash))
            line(ctx, x, y, CX+offset(a+3, 100), CY+offset(a+93, 100), 3, pal->line);
        dot(ctx, CX+offset(a, 52), CY+offset(a+90, 52), 1, pal->grid, 0);
    }
    for (int i = -12; i <= 12; ++i) {
        dot(ctx, CX+i*7, CY, 1, pal->grid, 0);
        dot(ctx, CX, CY+i*7, 1, pal->grid, 0);
    }
    for (int i = -1; i <= 1; i += 2) {
        line(ctx, CX+i*93, CY, CX+i*100, CY, 3, pal->line);
        line(ctx, CX, CY+i*93, CX, CY+i*100, 3, pal->line);
    }
    line(ctx, CX-8, CY, CX+8, CY, 2, pal->aim);
    line(ctx, CX, CY-8, CX, CY+8, 2, pal->aim);
    if (!ui.motion.valid) return;
    int x = ui.bx, y = ui.by;
    dot(ctx, x+2, y+3, 27, pal->shadow, 0);
    dot(ctx, x, y, 27, pal->blue, 4);
    dot(ctx, x-8, y-8, 7, pal->gold, 0);
    arc(ctx, x, y-1, 12, 44, 136, 4, 0xffffff);
    dot(ctx, x+21, y-20, 7, pal->pink, 2);
}

static void draw_actions(lv_draw_ctx_t *ctx)
{
    static const char *const caption[] = {"点击校准", "校准中", "已校准", "请放平"};
    if (!ui.motion.valid) {
        label(ctx, CX, 289, 160, ui.error ? "传感器异常" : "...", pal->ink);
    } else {
        dot(ctx, 116, 302, 15, pal->mint, 2);
        for (int i = -1; i <= 1; i += 2) {
            line(ctx, 116+i*17, 302, 116+i*10, 302, 2, pal->ink);
            line(ctx, 116, 302+i*17, 116, 302+i*10, 2, pal->ink);
        }
        dot(ctx, 116, 302, 6, pal->green, 2);
        label(ctx, CX, 289, 90, caption[ui.motion.notice], pal->ink);
        box(ctx, 237, 291, 15, 23, 5, pal->blue, 2);
        dot(ctx, 244, 302, 3, pal->gold, 0);
        arc(ctx, 244, 302, 15, 148, 212, 3, pal->pink);
        arc(ctx, 244, 302, 15, 328, 32, 3, pal->pink);
    }
    box(ctx, 146, 333, 68, 7, 4, pal->pink, 0);
}

static void draw(lv_draw_ctx_t *ctx)
{
    if (ctx->clip_area->y1 < 68) {
        label(ctx, 106, 37, 20, "X", pal->blue);
        readout(ctx, 145, ui.motion.angle_x);
        line(ctx, CX, 42, CX, 59, 2, pal->grid);
        label(ctx, 200, 37, 20, "Y", pal->pink);
        readout(ctx, 240, ui.motion.angle_y);
    }
    if (ctx->clip_area->y1 <= 274 && ctx->clip_area->y2 >= 68) draw_track(ctx);
    if (ctx->clip_area->y2 >= 280) draw_actions(ctx);
}

static void invalidate_ball(void)
{
    lv_area_t a = {ui.bx-32, ui.by-32, ui.bx+32, ui.by+32};
    lv_obj_invalidate_area(ui.page, &a);
}

static void invalidate_actions(void)
{
    lv_area_t a = {96, 281, 265, 323};
    lv_obj_invalidate_area(ui.page, &a);
}

static void page_event(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_DRAW_MAIN) {
        draw(lv_event_get_draw_ctx(event));
        return;
    }
    if (!ui.active) return;
    if (code == LV_EVENT_PRESS_LOST) ui.pressed = false;
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_RELEASED) return;
    lv_indev_t *indev = lv_indev_get_act();
    if (!indev) return;
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    if (code == LV_EVENT_PRESSED) {
        ui.pressed = true;
        ui.start = p;
        ui.press_faults = ui.faults ? ui.faults() : 0;
        return;
    }
    if (!ui.pressed) return;
    ui.pressed = false;
    if (ui.faults && ui.press_faults != ui.faults()) return;
    int dx = abs(p.x-ui.start.x), up = ui.start.y-p.y;
    bool tap = dx <= 12 && abs(up) <= 12;
    if ((ui.start.y >= 260 && up >= 45 && up > dx) ||
        (tap && p.y >= 323 && abs(p.x-CX) <= 55)) {
        e_badge_gsensor_close();
        ui.back();
    } else if (tap && p.y >= 280 && p.y <= 322 && ui.motion.valid) {
        if (p.x >= 94 && p.x < 222) {
            gs_motion_calibrate(&ui.motion, lv_tick_get());
            invalidate_actions();
        } else if (p.x >= 222 && p.x <= 268) {
            gs_motion_bounce(&ui.motion, lv_tick_get());
        }
    }
}

lv_obj_t *e_badge_gsensor_create(lv_obj_t *parent, void (*back)(void), uint32_t (*faults)(void))
{
    ui.back = back;
    ui.faults = faults;
    ui.page = lv_obj_create(parent);
    if (!ui.page) return NULL;
    lv_obj_remove_style_all(ui.page);
    lv_obj_set_size(ui.page, 360, 360);
    lv_obj_add_flag(ui.page, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(ui.page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(ui.page, page_event, LV_EVENT_ALL, NULL);
    return ui.page;
}

void e_badge_gsensor_set_theme(bool night)
{
    pal = night ? &night_colors : &day_colors;
}

void e_badge_gsensor_open(void)
{
    gs_motion_reset(&ui.motion);
    ui.active = true;
    ui.error = ui.pressed = false;
    ui.next_ms = lv_tick_get();
}

void e_badge_gsensor_close(void)
{
    if (!ui.active) return;
    ui.active = ui.running = ui.pressed = false;
    int rc = liot_accel_set_active(false);
    if (rc) LOG_WRN("DA228EC suspend failed: %d", rc);
}

static void update_motion(struct liot_accel_sample s, uint32_t now)
{
#ifdef CONFIG_E_BADGE_GSENSOR_SWAP_XY
    int16_t tmp = s.x;
    s.x = s.y;
    s.y = tmp;
#endif
#ifdef CONFIG_E_BADGE_GSENSOR_INVERT_X
    s.x = -s.x;
#endif
#ifdef CONFIG_E_BADGE_GSENSOR_INVERT_Y
    s.y = -s.y;
#endif
    struct gs_motion *m = &ui.motion;
    bool first = !m->valid;
    int ax = m->angle_x, ay = m->angle_y;
    enum gs_notice notice = m->notice;
    gs_motion_sample(m, s, now);
    int bx = (int)(CX + m->x + 0.5f), by = (int)(CY + m->y + 0.5f);
    if (bx != ui.bx || by != ui.by || first) {
        if (!first) invalidate_ball();
        ui.bx = bx;
        ui.by = by;
        invalidate_ball();
    }
    if (first || ax != m->angle_x || ay != m->angle_y) {
        lv_area_t a = {94, 37, 272, 66};
        lv_obj_invalidate_area(ui.page, &a);
    }
    if (first || notice != m->notice) invalidate_actions();
}

void e_badge_gsensor_poll(uint32_t now)
{
    if (!ui.active || (int32_t)(now - ui.next_ms) < 0) return;
    ui.next_ms = now + SAMPLE_MS;
    int rc;
    if (!ui.running) {
        rc = liot_accel_set_active(true);
        ui.running = rc == 0;
        if (!rc) return; /* Allow fresh samples after wake. */
    } else {
        struct liot_accel_sample sample;
        rc = liot_accel_read(&sample);
        if (!rc) {
            if (ui.error) LOG_INF("DA228EC recovered");
            ui.error = false;
            update_motion(sample, now);
            return;
        }
    }
    ui.running = false;
    ui.next_ms = now + RETRY_MS;
    if (!ui.error) {
        LOG_WRN("DA228EC unavailable: %d, retrying", rc);
        ui.error = true;
        gs_motion_reset(&ui.motion);
        lv_obj_invalidate(ui.page);
    }
}
