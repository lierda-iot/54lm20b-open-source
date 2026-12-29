#include "e_badge_gnss.h"
#include "gnss/gnss_service.h"
#include <stdio.h>
#include <string.h>
#ifdef CONFIG_E_BADGE_GNSS_BOOT_CAPTURE
#include "gnss/gnss_boot.h"
#endif

LV_FONT_DECLARE(e_badge_font_gnss);

static lv_obj_t *page;
static struct gnss_view view;
static uint32_t last_sweep, last_update;
static int sweep;
static bool debugging;
static char *rx_history;
static uint32_t debug_update, debug_revision;
enum { ROWS = 5 };
static struct { uint16_t start, len; bool gsv, continuation; } rows[ROWS];
static unsigned row_count, skip_rows;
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

static void text16(lv_draw_ctx_t *ctx, int x, int y, int w, const char *text,
                   uint32_t color, lv_text_align_t align)
{
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = &lv_font_montserrat_16;
    d.color = lv_color_hex(color);
    d.align = align;
    lv_area_t area = {x, y, x+w-1, y+19};
    lv_draw_label(ctx, &d, &area, text, NULL);
}

/* Wrap at glyph boundaries without changing the UART text. Keep the last
 * visible spans so partial LVGL redraws don't have to measure the log again. */
static void layout_debug(void)
{
    const struct gnss_debug *log = gnss_debug_get();
    unsigned end = skip_rows ? row_count - skip_rows : UINT32_MAX;
    row_count = 0;
    bool gsv = false;
    for (unsigned i = 0; i < log->size;) {
        bool continuation = i && log->lines[i-1];
        if (!continuation) gsv = log->lines[i] == '$' && strstr(log->lines+i, "GSV,");
        unsigned start = i, width = 0, field = i;
        while (log->lines[i]) {
            width += lv_font_get_glyph_width(&lv_font_montserrat_16,
                                             log->lines[i], log->lines[i+1]);
            if (width > 290 || i - start == 96) {
                if (field > start) i = field;
                break;
            }
            if (log->lines[i] == ',') field = i + 1;
            ++i;
        }
        if (row_count < end) {
            rows[row_count % ROWS].start = start;
            rows[row_count % ROWS].len = i - start;
            rows[row_count % ROWS].gsv = gsv;
            rows[row_count % ROWS].continuation = continuation;
        }
        ++row_count;
        if (!log->lines[i]) ++i;
    }
    debug_revision = log->revision;
}

static void draw_debug(lv_draw_ctx_t *ctx)
{
    const struct gnss_debug *log = gnss_debug_get();
    if (debug_revision != log->revision) layout_debug();
    const char *status = log->paused ? "HOLD" : log->idle ? "IDLE" : "LIVE";
    char text[97];
    snprintf(text, sizeof(text), "RX  %u    %s", (unsigned)log->baud, status);
    text16(ctx, 70, 44, 220, text, p->ink, LV_TEXT_ALIGN_CENTER);
    static const char *const names[] = {"GP", "GB", "GL", "GA"};
    for (int i = 0; i < 4; ++i) {
        int value = log->visible[i], x = 48 + i * 67;
        box(ctx, x, 70, 63, 28, value > 0 ? p->mint : p->sky, 0, 0);
        if (value < 0) snprintf(text, sizeof(text), "%s --", names[i]);
        else snprintf(text, sizeof(text), "%s %d", names[i], value);
        text16(ctx, x, 74, 63, text, p->ink, LV_TEXT_ALIGN_CENTER);
    }
    const struct gnss_diagnostics *d = &log->diagnostics;
    char used[4] = "--";
    if (d->quality != '-') snprintf(used, sizeof(used), "%u", d->used);
    snprintf(text, sizeof(text), "GGA %c   Used %s   RMC %c   GSA %c",
             d->quality, used, d->rmc, d->gsa);
    text16(ctx, 32, 103, 296, text, p->ink, LV_TEXT_ALIGN_CENTER);
    char cn[4][4] = {"--", "--", "--", "--"};
    for (int i = 0; i < 4; ++i) {
        if (d->cn0[i]) snprintf(cn[i], sizeof(cn[i]), "%u", d->cn0[i]);
    }
    snprintf(text, sizeof(text), "C/N0  %s  %s  %s  %s    OVF %u%s",
             cn[0], cn[1], cn[2], cn[3], d->overruns > 999 ? 999U : (unsigned)d->overruns,
             d->overruns > 999 ? "+" : "");
    text16(ctx, 32, 125, 296, text, d->overruns ? p->pink : p->blue, LV_TEXT_ALIGN_CENTER);
    unsigned end = row_count - skip_rows;
    unsigned first = end > ROWS ? end - ROWS : 0;
    /* Adjacent pages overlap by one row. Suppress a dangling tail here. */
    if (first && rows[first % ROWS].continuation) ++first;
    if (!end) text16(ctx, 40, 166, 280, !log->lines ? "No RX buffer" :
                     view.state == GNSS_ERROR ? "UART error" : "Waiting for RX...",
                     p->muted, LV_TEXT_ALIGN_CENTER);
    for (unsigned i = first; i < end; ++i) {
        unsigned slot = i % ROWS;
        memcpy(text, log->lines + rows[slot].start, rows[slot].len);
        text[rows[slot].len] = 0;
        text16(ctx, 32, 149 + 20 * (i - first), 296, text,
               rows[slot].gsv ? p->blue : p->ink,
               LV_TEXT_ALIGN_LEFT);
    }
    box(ctx, 126, 261, 108, 42, p->sky, 2, p->blue);
    text16(ctx, 126, 272, 108, log->paused ? "Resume" : "Pause", p->ink, LV_TEXT_ALIGN_CENTER);
    for (int i = 0; i < 2; ++i) {
        int x = i ? 267 : 93, dx = i ? -7 : 7;
        uint32_t color = (i ? skip_rows : first) ? p->ink : p->faint;
        box(ctx, x-21, 261, 42, 42, p->card, 2, color);
        line(ctx, x-dx/2, 282, x+dx/2, 274, color, 3);
        line(ctx, x-dx/2, 282, x+dx/2, 290, color, 3);
    }
}

void e_badge_gnss_tap(lv_point_t point)
{
    if (!debugging) {
        if (point.x < 116 || point.x > 244 || point.y < 267 || point.y > 310) return;
        debugging = true;
        skip_rows = 0;
    } else {
        if (point.y < 255 || point.y > 308) return;
        if (point.x >= 124 && point.x <= 236) {
            gnss_debug_pause(!gnss_debug_get()->paused);
            skip_rows = 0;
        } else if (point.x >= 68 && point.x <= 118) {
            if (!skip_rows) layout_debug();
            if (row_count <= skip_rows + ROWS) return;
            gnss_debug_pause(true);
            skip_rows += ROWS - 1;
        } else if (point.x >= 242 && point.x <= 292 && skip_rows) {
            skip_rows -= ROWS - 1;
        } else return;
    }
    layout_debug();
    lv_obj_invalidate(page);
}

bool e_badge_gnss_back(void)
{
    if (!debugging) return false;
    debugging = false;
    gnss_debug_pause(false);
    lv_obj_invalidate(page);
    return true;
}

static void draw(lv_event_t *event)
{
    static const char *const titles[] = {
        [GNSS_STARTING] = "GNSS · 启动中", [GNSS_SEARCHING] = "GNSS · 搜星中",
        [GNSS_FIXED] = "GNSS · 已定位", [GNSS_LOST] = "GNSS · 信号丢失",
        [GNSS_NO_DATA] = "GNSS · 无数据", [GNSS_ERROR] = "GNSS · 设备异常"
    };
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    if (ctx->clip_area->y2 >= 332) box(ctx, 144, 332, 72, 7, p->pink, 0, 0);
    if (debugging) {
        draw_debug(ctx);
        return;
    }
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
    if (ctx->clip_area->y2 >= 269) {
        box(ctx, 121, 269, 118, 40, p->sky, 2, p->blue);
        text16(ctx, 121, 279, 118, "Debug", p->ink, LV_TEXT_ALIGN_CENTER);
    }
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
#ifdef CONFIG_E_BADGE_GNSS_BOOT_CAPTURE
    gnss_boot_replay();
#endif
    view = (struct gnss_view){.state = GNSS_STARTING};
    last_sweep = last_update = now;
    sweep = 45;
    gnss_service_open(now);
    /* Use the existing UI pool only while GNSS owns the screen. */
    if (!rx_history) rx_history = lv_mem_alloc(2048);
    gnss_debug_attach(rx_history, 2048);
}

void e_badge_gnss_close(void)
{
    debugging = false;
    gnss_service_close();
    if (rx_history) lv_mem_free(rx_history);
    rx_history = NULL;
    view = (struct gnss_view){.state = GNSS_STARTING};
}

void e_badge_gnss_poll(uint32_t now)
{
    const struct gnss_view *next = gnss_service_poll(now);
    if (!next) return;
    if (debugging) {
        view = *next;
        if (debug_revision != gnss_debug_get()->revision && now - debug_update >= 200) {
            debug_update = now;
            layout_debug();
            lv_area_t area = {30, 42, 329, 305};
            lv_obj_invalidate_area(page, &area);
        }
        return;
    }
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
