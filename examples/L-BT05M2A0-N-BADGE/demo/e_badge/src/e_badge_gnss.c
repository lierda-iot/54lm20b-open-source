#include "e_badge_gnss.h"
#include "gnss/gnss_service.h"

LV_FONT_DECLARE(e_badge_font_gnss);

static lv_obj_t *page;
static struct gnss_view view;
static uint32_t last_sweep, last_update;
static int sweep;
static const struct palette {
    uint32_t ink, muted, faint, blue, yellow, pink, green, mint, sky, card, cyan;
} day = {
    0x161823, 0x5a6072, 0xdedfe4, 0x0075e3, 0xffb800, 0xff4d8d,
    0x00c48c, 0xd9f9ee, 0xdceeff, 0xffffff, 0x00acec
}, night = {
    0xf5f3ff, 0x98a2c4, 0x383951, 0x2e9bff, 0xffd166, 0xff4d9e,
    0x39ff9e, 0x0e3826, 0x112b52, 0x15102b, 0x00f0ff
}, *p = &day;

static void box(lv_draw_ctx_t *ctx, int x, int y, int w, int h, uint32_t color,
                int stroke, uint32_t border)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(color);
    d.border_width = stroke;
    d.border_color = lv_color_hex(border);
    d.radius = LV_RADIUS_CIRCLE;
    lv_area_t a = {x, y, x+w-1, y+h-1};
    lv_draw_rect(ctx, &d, &a);
}

static void line(lv_draw_ctx_t *ctx, int x, int y, int u, int v, uint32_t color, int width)
{
    lv_point_t a = {x, y}, b = {u, v};
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = width;
    d.color = lv_color_hex(color);
    d.round_start = d.round_end = true;
    lv_draw_line(ctx, &d, &a, &b);
}

static int offset(int angle, int radius)
{
    return (lv_trigo_sin(angle) * radius + 16384) >> 15;
}

/* v3 gnss-signal, gnss-coord and gnss-searching drawn in-place so the
 * receiver can change individual bars, the fix marker and the sweep. */
static void draw_icons(lv_draw_ctx_t *ctx)
{
    if (ctx->clip_area->x1 < 215) {
        const uint32_t bars[] = {p->blue, p->yellow, p->pink};
        for (int i = 0; i < 3; ++i) {
            int h = 20 + i*9;
            box(ctx, 85+i*14, 162-h, 10, h, i < view.bars ? bars[i] : p->faint, 2, p->ink);
        }
        box(ctx, 84, 122, 11, 11, view.bars ? p->green : p->faint, 2, p->ink);

        bool fixed = view.state == GNSS_FIXED;
        uint32_t grid = fixed ? p->blue : p->muted;
        box(ctx, 151, 113, 59, 59, fixed ? p->mint : p->card, 4, p->ink);
        for (int a = 0; a < 360; a += 15) {
            line(ctx, 180+offset(a,11), 142+offset(a+90,25),
                 180+offset(a+15,11), 142+offset(a+105,25), grid, 3);
        }
        line(ctx, 155, 142, 205, 142, grid, 3);
        box(ctx, 183, 123, 15, 15, fixed ? p->pink : p->faint, 3, p->ink);
    }

    box(ctx, 235, 120, 45, 45, p->sky, 0, 0);
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.width = 3;
    arc.color = lv_color_hex(p->ink);
    lv_point_t center = {257, 142};
    for (int a = 0; a < 360; a += 30)
        lv_draw_arc(ctx, &arc, &center, 24, a, a+19);
    box(ctx, 244, 129, 27, 27, p->card, 3, p->cyan);
    line(ctx, 257, 142, 257+offset(sweep,19), 142-offset(sweep+90,19), p->pink, 4);
    box(ctx, 252, 137, 11, 11, p->blue, 0, 0);
}

static void label(lv_draw_ctx_t *ctx, int y, const char *text, uint32_t color)
{
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = &e_badge_font_gnss;
    d.color = lv_color_hex(color);
    d.align = LV_TEXT_ALIGN_CENTER;
    lv_area_t area = {52, y, 307, y+26};
    lv_draw_label(ctx, &d, &area, text, NULL);
}

static void draw(lv_event_t *event)
{
    static const char *const titles[] = {
        [GNSS_STARTING] = "GNSS · 启动中", [GNSS_SEARCHING] = "GNSS · 搜星中",
        [GNSS_FIXED] = "GNSS · 已定位", [GNSS_LOST] = "GNSS · 信号丢失",
        [GNSS_NO_DATA] = "GNSS · 无数据", [GNSS_ERROR] = "GNSS · 设备异常"
    };
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    if (ctx->clip_area->y1 <= 75) label(ctx, 47, titles[view.state], p->muted);
    if (ctx->clip_area->y1 <= 175 && ctx->clip_area->y2 >= 110) draw_icons(ctx);
    if (ctx->clip_area->y2 >= 193 && ctx->clip_area->y1 <= 266) {
        for (int i = 0; i < 2; ++i) {
            char text[24];
            if (view.has_position) gnss_format_coordinate(text, i ? view.lon : view.lat, i == 0);
            label(ctx, 195 + i*41, view.has_position ? text : "--° --′ --″",
                  view.state == GNSS_FIXED ? p->ink : p->muted);
        }
    }
    if (ctx->clip_area->y2 >= 332) box(ctx, 144, 332, 72, 7, p->pink, 0, 0);
}

lv_obj_t *e_badge_gnss_create(lv_obj_t *parent, lv_event_cb_t input)
{
    page = lv_obj_create(parent);
    if (!page) return NULL;
    lv_obj_remove_style_all(page);
    lv_obj_set_size(page, 360, 360);
    lv_obj_add_flag(page, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(page, input, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(page, draw, LV_EVENT_DRAW_MAIN, NULL);
    return page;
}

void e_badge_gnss_set_theme(bool dark)
{
    p = dark ? &night : &day;
}

void e_badge_gnss_open(uint32_t now)
{
    view = (struct gnss_view){.state = GNSS_STARTING};
    last_sweep = last_update = now;
    sweep = 45;
    gnss_service_open(now);
}

void e_badge_gnss_close(void)
{
    gnss_service_close();
    view = (struct gnss_view){.state = GNSS_STARTING};
}

void e_badge_gnss_poll(uint32_t now)
{
    const struct gnss_view *next = gnss_service_poll(now);
    if (!next) return;
    bool changed = next->state != view.state;
    if (changed || next->bars != view.bars ||
        (now - last_update >= 1000 && (next->lat != view.lat || next->lon != view.lon))) {
        if (changed) sweep = 45;
        view = *next;
        last_update = now;
        lv_area_t area = {52, 45, 307, 265};
        lv_obj_invalidate_area(page, &area);
    }
    if ((view.state == GNSS_SEARCHING || view.state == GNSS_LOST) && now-last_sweep >= 100) {
        sweep = (sweep + 18) % 360;
        last_sweep = now;
        lv_area_t area = {231, 116, 283, 168};
        lv_obj_invalidate_area(page, &area);
    }
}
