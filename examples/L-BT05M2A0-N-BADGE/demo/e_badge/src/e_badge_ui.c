#include "e_badge_ui.h"
#include "e_badge_audio.h"
#include "lcd_board.h"
#include "battery/e_badge_battery.h"
#include "battery_diagnostics.h"
#include "e_badge_recorder.h"
#include "e_badge_music.h"
#include "e_badge_album.h"
#include "e_badge_gsensor.h"
#include "e_badge_gnss.h"
#include "friend/connection.h"
#include <string.h>
#include "e_badge_image.h"
#include "e_badge_icons.h"
#include <zephyr/kernel.h>
#include <stdbool.h>
#include <stdlib.h>

LV_FONT_DECLARE(e_badge_font_menu);
LV_FONT_DECLARE(e_badge_font_boot);
LV_FONT_DECLARE(e_badge_font_logo);
#define SIZE 360
#define THEME_LEFT 46
#define THEME_RIGHT 186
#define THEME_TOP 110
#define THEME_WIDTH 128
#define THEME_HEIGHT 58
#define MENU_COUNT 9
#define TAP_LIMIT 10
#define DRAG_LOCK 24
#define SWIPE_COMMIT 60
#define SLIDE_WIDTH 180
#define SLIDE_HEIGHT 190
#define SLIDE_LEFT ((SIZE - SLIDE_WIDTH) / 2)
#define SLIDE_TOP 16

enum e_badge_page
{
    PAGE_MENU,
    PAGE_FUNCTION,
    PAGE_SETTINGS,
    PAGE_THEME,
    PAGE_CHARGE,
    PAGE_VOLUME,
    PAGE_RECORDER,
    PAGE_MUSIC,
    PAGE_ALBUM,
    PAGE_GSENSOR,
    PAGE_FRIEND,
    PAGE_GNSS
};
struct e_badge_palette
{
    uint32_t bg, ink, muted, accent, border, card, selected;
    const lv_img_dsc_t *const *icons;
};
static const struct e_badge_palette e_badge_ui_palettes[] = {
    {0xfffdf8, 0x161823, 0x5a6072, 0xff4d8d, 0xe8e3d8, 0xffffff, 0xffe2ed, e_badge_icons_day},
    {0x090617, 0xf5f3ff, 0x98a2c4, 0xff4d9e, 0x25203c, 0x15102b, 0x3d122c, e_badge_icons_night},
};

static const struct
{
    const char *title;
    enum e_badge_icon_id icon;
} e_badge_ui_items[MENU_COUNT] = {
    {"相册", E_BADGE_ICON_ALBUM},       {"录音", E_BADGE_ICON_RECORDER}, {"G-sensor", E_BADGE_ICON_GSENSOR},
    {"GNSS", E_BADGE_ICON_GNSS},        {"设置", E_BADGE_ICON_SETTINGS}, {"AI Robot", E_BADGE_ICON_AI_ROBOT},
    {"探索更多", E_BADGE_ICON_EXPLORE}, {"音乐", E_BADGE_ICON_MUSIC},
    {"碰一碰加好友", E_BADGE_ICON_BUMP_FRIEND},
};
enum hit
{
    HIT_NONE,
    HIT_PREV,
    HIT_NEXT,
    HIT_ENTER,
    HIT_SEND,
    HIT_GNSS,
    HIT_BACK,
    HIT_THEME_SETTING,
    HIT_CHARGE,
    HIT_VOLUME,
    HIT_DAY,
    HIT_NIGHT
};
enum setting_row
{
    ROW_DISPLAY, ROW_VOLUME, ROW_BATTERY, ROW_FONT, ROW_DAY, ROW_NIGHT, SETTING_COUNT
};

/* Keep the circular settings layout and its touch targets in sync. */
static const struct
{
    const char *title;
    enum hit action;
    int x, y, width, height;
} settings_rows[SETTING_COUNT] = {
    [ROW_DISPLAY] = {"显示与亮度", HIT_THEME_SETTING, 58, 89, 244, 43},
    [ROW_VOLUME] = {"音量", HIT_VOLUME, 58, 138, 244, 43},
    [ROW_BATTERY] = {"电池", HIT_CHARGE, 58, 187, 244, 43},
    [ROW_FONT] = {"字号设置", HIT_NONE, 58, 236, 244, 43},
    [ROW_DAY] = {"白天", HIT_DAY, THEME_LEFT, THEME_TOP, THEME_WIDTH, THEME_HEIGHT},
    [ROW_NIGHT] = {"黑夜", HIT_NIGHT, THEME_RIGHT, THEME_TOP, THEME_WIDTH, THEME_HEIGHT},
};

static bool is_theme_option(unsigned i)
{
    return settings_rows[i].action == HIT_DAY || settings_rows[i].action == HIT_NIGHT;
}

static struct
{
    lv_obj_t *root, *menu, *function, *settings, *theme_page, *recorder, *music, *album, *rim;
    lv_obj_t *gsensor, *gnss;
    lv_obj_t *friend_page, *friend_image, *friend_status, *friend_name, *friend_address, *friend_bar;
    lv_obj_t *charge_page, *charge_labels[4], *charge_values[4], *charge_arrow;
    lv_obj_t *battery_icon, *alert, *alert_icon, *alert_text;
    struct e_badge_battery_view reading;
    lv_obj_t *back[5], *page_titles[4], *rows[SETTING_COUNT], *row_titles[SETTING_COUNT];
    lv_obj_t *volume_page, *volume_slider, *volume_value, *volume_arrow;
    lv_obj_t *volume_min, *volume_max, *speaker;
    lv_obj_t *brightness, *brightness_title, *brightness_value, *sun;
    lv_obj_t *font_value, *row_arrow, *radios[2], *radio_dots[2];
    lv_obj_t *slides[3], *images[3], *titles[3], *dots[MENU_COUNT], *arrows[2];
    uint32_t (*fault_count)(void);
    uint32_t press_faults;
    lv_point_t start;
    enum hit pressed;
    unsigned int index;
    int offset, pending_step;
    enum e_badge_page page;
    bool active, moved, swiping, animating, night;
} e_badge_ui_state;

enum { FRAME_X = 53, FRAME_W = 254, FRAME_H = 66, RX_TOP = 155, TX_TOP = 230 };
static struct friend_view friend_display;
static bool send_pressed;

static bool send_enabled(void)
{
    enum friend_tx_state state = friend_display.frames.state;
    return friend_has_channel(friend_display.stage) &&
           (state == TX_READY || state == TX_SENT || state == TX_FAILED);
}

static void invalidate_frame(int top)
{
    lv_area_t area = {FRAME_X, top, FRAME_X + FRAME_W - 1, top + FRAME_H - 1};
    lv_obj_invalidate_area(e_badge_ui_state.friend_page, &area);
}

static const struct e_badge_palette *e_badge_ui_palette(void)
{
    return &e_badge_ui_palettes[e_badge_ui_state.night ? 1 : 0];
}

static enum cat1_signal cellular;
static const lv_area_t signal_area = {120, 24, 185, 49};

void e_badge_ui_signal(enum cat1_signal signal)
{
    if (cellular == signal) return;
    cellular = signal;
    lv_obj_invalidate_area(e_badge_ui_state.menu, &signal_area);
}

static void draw_cellular(lv_event_t *event)
{
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    if (ctx->clip_area->y1 > signal_area.y2 || ctx->clip_area->y2 < signal_area.y1) return;
    static const char *const labels[] = {
        [CAT1_NO_SIM] = "No SIM", [CAT1_PIN] = "PIN",
        [CAT1_DENIED] = "Denied", [CAT1_POWER] = "PWR", [CAT1_ERROR] = "AT ERR"
    };
    const struct e_badge_palette *palette = e_badge_ui_palette();
    const bool searching = cellular == CAT1_SEARCH || cellular == CAT1_UNKNOWN;
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.align = LV_TEXT_ALIGN_CENTER;
    lv_area_t text = signal_area;
    if (!searching && cellular < CAT1_ONE) {
        text.y1 = 27;
        d.font = &lv_font_montserrat_16;
        d.color = lv_color_hex(e_badge_ui_state.night ? 0xff8989 : 0xba2435);
        lv_draw_label(ctx, &d, &text, labels[cellular], NULL);
        return;
    }
    if (!searching) {
        text.x1 = 128;
        text.x2 = 150;
        text.y1 = 29;
        d.font = &lv_font_montserrat_14;
        d.color = lv_color_hex(palette->ink);
        lv_draw_label(ctx, &d, &text, "4G", NULL);
    }
    /* Search dashes share the same four columns and baseline as the bars. */
    lv_draw_rect_dsc_t bar;
    lv_draw_rect_dsc_init(&bar);
    bar.radius = searching ? 1 : 2;
    const int bottom = 44;
    for (int i = 0; i < 4; ++i) {
        int x = 154 + i * 8;
        int height = searching ? 3 : 4 * (i + 1);
        lv_area_t rect = {x, bottom - height + 1, x + 5, bottom};
        bool active = searching || i <= (int)cellular - CAT1_ONE;
        bar.bg_color = lv_color_hex(active ? palette->ink :
                                    (e_badge_ui_state.night ? 0x43425a : 0xd5d6dc));
        lv_draw_rect(ctx, &bar, &rect);
    }
}

static const char *battery_state(uint8_t mode)
{
    switch (mode) {
    case LIOT_CHARGE_BATTERY: return "放电";
    case LIOT_CHARGE_USB_IDLE: return "USB 空闲";
    case LIOT_CHARGE_TRICKLE: return "预充";
    case LIOT_CHARGE_CC: return "恒流 CC";
    case LIOT_CHARGE_CV: return "恒压 CV";
    case LIOT_CHARGE_COMPLETE: return "充电完成";
    case LIOT_CHARGE_PAUSED: return "暂停";
    case LIOT_CHARGE_SUPPLEMENT: return "补充供电";
    case LIOT_CHARGE_FAULT: return "故障";
    case DIAG_DISABLED: return "未启用";
    case DIAG_LOCKED: return "锁定";
    default: return "--";
    }
}

static enum e_badge_icon_id battery_icon_id(const struct e_badge_battery_view *v)
{
    if (v->mode == LIOT_CHARGE_TRICKLE || v->mode == LIOT_CHARGE_CC || v->mode == LIOT_CHARGE_CV)
        return E_BADGE_ICON_SYS_BATTERY_CHARGING;
    if (!v->mv || v->percent > 100 || !v->percent) return E_BADGE_ICON_SYS_BATTERY_0;
    if (v->percent <= 10) return E_BADGE_ICON_SYS_BATTERY_LOW;
    if (v->percent <= 20) return E_BADGE_ICON_SYS_BATTERY_YELLOW;
    if (v->percent <= 47) return E_BADGE_ICON_SYS_BATTERY_1;
    if (v->percent <= 73) return E_BADGE_ICON_SYS_BATTERY_2;
    return E_BADGE_ICON_SYS_BATTERY;
}

static void battery_colors(void)
{
    const struct e_badge_palette *palette = e_badge_ui_palette();
    uint8_t mode = e_badge_ui_state.reading.mode;
    enum e_badge_icon_id id = battery_icon_id(&e_badge_ui_state.reading);
    lv_img_set_src(e_badge_ui_state.battery_icon, palette->icons[id]);
    lv_img_set_src(e_badge_ui_state.alert_icon, palette->icons[E_BADGE_ICON_SYS_BATTERY_LOW]);
    bool error = mode == LIOT_CHARGE_FAULT || mode == DIAG_LOCKED;
    for (int i = 0; i < 4; ++i) {
        lv_obj_set_style_text_color(e_badge_ui_state.charge_labels[i], lv_color_hex(palette->muted), 0);
        uint32_t color = i == 3 && error ? (e_badge_ui_state.night ? 0xff8989 : 0xba2435) : palette->ink;
        lv_obj_set_style_text_color(e_badge_ui_state.charge_values[i], lv_color_hex(color), 0);
    }
}

static void charge_details(const struct e_badge_battery_view *v)
{
    lv_obj_t **values = e_badge_ui_state.charge_values;
    if (v->mv && v->percent <= 100)
        lv_label_set_text_fmt(values[0], "%u%%", (unsigned)v->percent);
    else
        lv_label_set_text_static(values[0], "--%");
    if (v->mv)
        lv_label_set_text_fmt(values[1], "%u.%03u V", v->mv / 1000U, v->mv % 1000U);
    else
        lv_label_set_text_static(values[1], "-- V");
    if (v->current_valid) {
        unsigned int magnitude = (unsigned int)abs(v->current_ua);
        unsigned int hundredths = (magnitude + 5U) / 10U;
        lv_label_set_text_fmt(values[2], "%s%u.%02u mA",
                              !hundredths ? "" : (v->current_ua < 0 ? "-" : "+"),
                              hundredths / 100U, hundredths % 100U);
    } else {
        lv_label_set_text_static(values[2], "-- mA");
    }
    if (v->mode == LIOT_CHARGE_FAULT && v->error)
        lv_label_set_text_fmt(values[3], "故障 %02X", (unsigned)v->error);
    else
        lv_label_set_text_static(values[3], battery_state(v->mode));
}

void e_badge_ui_battery(const struct e_badge_battery_view *v)
{
    struct e_badge_battery_view *old = &e_badge_ui_state.reading;
    lv_obj_t *alert = e_badge_ui_state.alert;
    if (e_badge_ui_state.page == PAGE_CHARGE) charge_details(v);
    if (old->level != v->level || old->seconds != v->seconds) {
        lv_obj_add_flag(alert, LV_OBJ_FLAG_HIDDEN);
        if (v->level == POWER_COUNTDOWN || v->level == POWER_SIMULATED || v->level == POWER_LOW) {
            if (v->level == POWER_COUNTDOWN)
                lv_label_set_text_fmt(e_badge_ui_state.alert_text, "SIM %us", (unsigned)v->seconds);
            else
                lv_label_set_text_static(e_badge_ui_state.alert_text,
                                         v->level == POWER_LOW ? "LOW" : "SIM / USB");
            lv_obj_set_style_bg_color(alert, lv_color_hex(v->level == POWER_LOW ? 0x994900 : 0xb7213c), 0);
            lv_obj_clear_flag(alert, LV_OBJ_FLAG_HIDDEN);
        }
    }
    bool changed = old->mode != v->mode || old->error != v->error ||
                   battery_icon_id(old) != battery_icon_id(v);
    *old = *v;
    if (changed) battery_colors();
}

static lv_obj_t *e_badge_ui_box(lv_obj_t *parent, int width, int height)
{
    lv_obj_t *obj = lv_obj_create(parent);
    if (!obj) return NULL;
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, width, height);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return obj;
}
/* Ease out from 0 to 255. Use elapsed time so slow flushes skip frames. */
static int boot_ease(int elapsed, int duration)
{
    if (elapsed <= 0) return 0;
    if (elapsed >= duration) return 255;
    int left = duration - elapsed;
    return 255 - 255 * left * left / (duration * duration);
}

void e_badge_ui_boot(void)
{
    const bool night = IS_ENABLED(CONFIG_E_BADGE_NIGHT_THEME);
    const struct e_badge_palette *palette = &e_badge_ui_palettes[night];
    const uint32_t colors[] = {night ? 0x2e9bff : 0x0075e3, palette->accent, 0xffb800};
    lv_obj_t *screen = lv_scr_act();
    lv_obj_set_style_bg_color(screen, lv_color_hex(palette->bg), 0);
    lv_obj_t *logo = lv_label_create(screen);
    lv_obj_t *hint = lv_label_create(screen);
    lv_obj_t *dots[3];
    if (!logo || !hint) goto cleanup;
    lv_obj_set_style_text_font(logo, &e_badge_font_logo, 0);
    lv_obj_set_style_text_color(logo, lv_color_hex(colors[0]), 0);
    lv_label_set_recolor(logo, true);
    lv_label_set_text_static(logo, night ? "Lierda #FF4D9E Ai#" : "Lierda #FF4D8D Ai#");
    lv_obj_align(logo, LV_ALIGN_CENTER, 0, -31);
    lv_obj_set_style_text_font(hint, &e_badge_font_boot, 0);
    lv_obj_set_style_text_color(hint, lv_color_hex(palette->muted), 0);
    lv_label_set_text_static(hint, "正在唤醒电子吧唧...");
    lv_obj_align(hint, LV_ALIGN_CENTER, 0, 39);
    lv_obj_update_layout(logo);
    lv_obj_set_style_transform_pivot_x(logo, lv_obj_get_width(logo) / 2, 0);
    lv_obj_set_style_transform_pivot_y(logo, lv_obj_get_height(logo) / 2, 0);
    for (int i = 0; i < 3; ++i) {
        dots[i] = e_badge_ui_box(screen, 10, 10);
        if (!dots[i]) goto cleanup;
        lv_obj_set_style_radius(dots[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dots[i], lv_color_hex(colors[i]), 0);
    }

    /* The power key and PMIC keep running on the system workqueue. */
    uint32_t start = lv_tick_get();
    for (uint32_t ms = 0; ms < 1200U; ms = lv_tick_elaps(start)) {
        int t = (int)ms;
        int fade = boot_ease(t, 480);
        lv_obj_set_style_transform_zoom(logo, 184 + fade * 72 / 255, 0);
        lv_obj_set_style_text_opa(logo, fade, 0);
        lv_obj_set_style_text_opa(hint, boot_ease(t - 380, 360), 0);
        for (int i = 0; i < 3; ++i) {
            int age = t - 120 - i * 95;
            int p = boot_ease(age, 340);
            int jump = boot_ease(age - 320, 160) - boot_ease(age - 480, 180);
            int size = 4 + 6 * p / 255;
            lv_obj_set_size(dots[i], size, size);
            lv_obj_align(dots[i], LV_ALIGN_CENTER, (i - 1) * (42 - 24 * p / 255),
                         7 + (255 - p) * 12 / 255 - jump * 7 / 255);
            lv_obj_set_style_bg_opa(dots[i], p, 0);
        }
        lv_timer_handler();
        k_msleep(16);
    }
cleanup:
    /* Free the animation before constructing the larger menu object tree. */
    lv_obj_clean(screen);
}

static lv_obj_t *e_badge_ui_image(lv_obj_t *parent, const lv_img_dsc_t *source, int x, int y)
{
    lv_obj_t *obj = lv_img_create(parent);
    lv_img_set_src(obj, source);
    lv_obj_set_pos(obj, x, y);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}
static void e_badge_ui_position_slides(void *unused, int32_t offset)
{
    (void)unused;
    e_badge_ui_state.offset = offset;
    for (int i = 0; i < 3; ++i)
        lv_obj_set_x(e_badge_ui_state.slides[i], SLIDE_LEFT + (i - 1) * SIZE + offset);
}
static void e_badge_ui_refresh_menu(void)
{
    const struct e_badge_palette *palette = e_badge_ui_palette();
    for (int i = 0; i < 3; ++i)
    {
        unsigned int n = ((int)e_badge_ui_state.index + i - 1 + MENU_COUNT) % MENU_COUNT;
        lv_img_set_src(e_badge_ui_state.images[i], palette->icons[e_badge_ui_items[n].icon]);
        lv_label_set_text(e_badge_ui_state.titles[i], e_badge_ui_items[n].title);
        lv_obj_align(e_badge_ui_state.titles[i], LV_ALIGN_TOP_MID, 0, 170 - SLIDE_TOP);
    }
    for (int i = 0; i < MENU_COUNT; ++i)
    {
        bool selected = (unsigned)i == e_badge_ui_state.index;
        int width = selected ? 18 : 7;
        lv_obj_set_size(e_badge_ui_state.dots[i], width, 7);
        lv_obj_set_pos(e_badge_ui_state.dots[i], (SIZE - (MENU_COUNT - 1) * 18) / 2 + i * 18 - width / 2, 310);
        lv_obj_set_style_bg_color(e_badge_ui_state.dots[i],
                                  lv_color_hex(selected ? palette->accent : palette->border), 0);
    }
    e_badge_ui_position_slides(NULL, 0);
}
static void e_badge_ui_slide_finished(lv_anim_t *animation)
{
    (void)animation;
    e_badge_ui_state.index =
        ((int)e_badge_ui_state.index + e_badge_ui_state.pending_step + MENU_COUNT) % MENU_COUNT;
    e_badge_ui_state.pending_step = 0;
    e_badge_ui_state.animating = false;
    e_badge_ui_refresh_menu();
}
static void e_badge_ui_animate_slide(int step)
{
    e_badge_ui_state.pending_step = step;
    int target = -step * SIZE;
    if (e_badge_ui_state.offset == target)
    {
        e_badge_ui_slide_finished(NULL);
        return;
    }
    e_badge_ui_state.animating = true;
    lv_anim_t animation;
    lv_anim_init(&animation);
    lv_anim_set_var(&animation, &e_badge_ui_state);
    lv_anim_set_values(&animation, e_badge_ui_state.offset, target);
    lv_anim_set_time(&animation, LV_MAX(80, abs(target - e_badge_ui_state.offset) * 200 / SIZE));
    lv_anim_set_exec_cb(&animation, e_badge_ui_position_slides);
    lv_anim_set_path_cb(&animation, lv_anim_path_ease_out);
    lv_anim_set_ready_cb(&animation, e_badge_ui_slide_finished);
    if (!lv_anim_start(&animation))
        e_badge_ui_slide_finished(NULL);
}
static bool e_badge_ui_inside(lv_point_t p, int x, int y, int w, int h)
{
    return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h;
}
static enum hit e_badge_ui_hit_test(lv_point_t point)
{
    if (e_badge_ui_state.page == PAGE_GNSS)
        return e_badge_ui_inside(point, 125, 311, 110, 44) ? HIT_BACK : HIT_GNSS;
    if (e_badge_ui_state.page == PAGE_FRIEND)
    {
        if (send_enabled() && e_badge_ui_inside(point, FRAME_X, TX_TOP, FRAME_W, FRAME_H))
            return HIT_SEND;
        return e_badge_ui_inside(point, 125, 311, 110, 44) ? HIT_BACK : HIT_NONE;
    }
    if (e_badge_ui_state.page != PAGE_MENU)
    {
        if (e_badge_ui_inside(point, 44, 44, 48, 48))
            return HIT_BACK;
        if (e_badge_ui_state.page == PAGE_SETTINGS || e_badge_ui_state.page == PAGE_THEME)
        {
            for (unsigned i = 0; i < SETTING_COUNT; ++i)
            {
                if (is_theme_option(i) != (e_badge_ui_state.page == PAGE_THEME)) continue;
                if (e_badge_ui_inside(point, settings_rows[i].x, settings_rows[i].y,
                                     settings_rows[i].width, settings_rows[i].height))
                    return settings_rows[i].action;
            }
        }
        return HIT_NONE;
    }
    if (e_badge_ui_inside(point, 28, 140, 48, 48))
        return HIT_PREV;
    if (e_badge_ui_inside(point, 284, 140, 48, 48))
        return HIT_NEXT;
    if (e_badge_ui_inside(point, 108, 92, 144, 144) || e_badge_ui_inside(point, 60, 244, 240, 38))
        return HIT_ENTER;
    return HIT_NONE;
}
static void e_badge_ui_pressed_style(enum hit hit)
{
    if (send_pressed != (hit == HIT_SEND)) {
        send_pressed = hit == HIT_SEND;
        invalidate_frame(TX_TOP);
    }
    lv_obj_set_style_img_opa(e_badge_ui_state.arrows[0], hit == HIT_PREV ? LV_OPA_60 : LV_OPA_COVER, 0);
    lv_obj_set_style_img_opa(e_badge_ui_state.arrows[1], hit == HIT_NEXT ? LV_OPA_60 : LV_OPA_COVER, 0);
    lv_obj_set_style_img_opa(e_badge_ui_state.images[1], hit == HIT_ENTER ? LV_OPA_70 : LV_OPA_COVER, 0);
}
static void e_badge_ui_update_drag(lv_point_t point)
{
    int dx = point.x - e_badge_ui_state.start.x, dy = point.y - e_badge_ui_state.start.y;
    if (abs(dx) > TAP_LIMIT || abs(dy) > TAP_LIMIT)
    {
        e_badge_ui_state.moved = true;
        e_badge_ui_pressed_style(HIT_NONE);
    }
    if (e_badge_ui_state.page != PAGE_MENU)
        return;
    if (!e_badge_ui_state.swiping && abs(dx) >= DRAG_LOCK && abs(dx) * 2 > abs(dy) * 3)
        e_badge_ui_state.swiping = true;
    if (e_badge_ui_state.swiping)
        e_badge_ui_position_slides(NULL, LV_CLAMP(-SIZE, dx, SIZE));
}
static void brightness_sync(void)
{
    uint8_t level = liot_lcd_get_brightness(board_lcd);
    lv_slider_set_value(e_badge_ui_state.brightness, level, LV_ANIM_OFF);
    lv_label_set_text_fmt(e_badge_ui_state.brightness_value, "%u%%", (unsigned)level);
}

static void brightness_changed(lv_event_t *event)
{
    uint8_t level = (uint8_t)lv_slider_get_value(lv_event_get_target(event));
    if (liot_lcd_set_brightness(board_lcd, level) != 0)
    {
        brightness_sync();
        return;
    }
    lv_label_set_text_fmt(e_badge_ui_state.brightness_value, "%u%%", (unsigned)level);
}

static void slider_style(lv_obj_t *slider, uint32_t color)
{
    /* Keep the touch target taller than the visible track. */
    lv_obj_remove_style_all(slider);
    lv_obj_set_ext_click_area(slider, 16);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_border_width(slider, 1, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_hex(color), LV_PART_INDICATOR);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_border_width(slider, 3, LV_PART_KNOB);
    lv_obj_set_style_border_color(slider, lv_color_hex(color), LV_PART_KNOB);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, 5, LV_PART_KNOB);
}

static bool brightness_create(lv_obj_t *parent)
{
    lv_obj_t *title = e_badge_ui_state.brightness_title = lv_label_create(parent);
    lv_obj_t *value = e_badge_ui_state.brightness_value = lv_label_create(parent);
    lv_obj_t *sun = e_badge_ui_state.sun = lv_label_create(parent);
    lv_obj_t *slider = e_badge_ui_state.brightness = lv_slider_create(parent);
    if (!title || !value || !sun || !slider) return false;

    lv_obj_set_style_text_font(title, &e_badge_font_menu, 0);
    lv_obj_set_style_text_font(value, &e_badge_font_menu, 0);
    lv_obj_set_style_text_font(sun, &e_badge_font_menu, 0);
    lv_label_set_text_static(title, "屏幕亮度");
    lv_label_set_text_static(sun, "☀");
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 54, 25);
    lv_obj_align(value, LV_ALIGN_RIGHT_MID, -54, 25);
    lv_obj_align(sun, LV_ALIGN_LEFT_MID, 56, 73);

    slider_style(slider, 0x087ff5);
    lv_obj_set_size(slider, 204, 12);
    lv_obj_set_pos(slider, 94, 247);
    lv_slider_set_range(slider, 1, 100);
    lv_obj_add_event_cb(slider, brightness_changed, LV_EVENT_VALUE_CHANGED, NULL);
    return true;
}

static void speaker_draw(lv_event_t *event)
{
    lv_area_t bounds;
    lv_obj_get_coords(lv_event_get_target(event), &bounds);
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    lv_coord_t x = bounds.x1, y = bounds.y1 + 16;
    lv_draw_rect_dsc_t fill;
    lv_draw_rect_dsc_init(&fill);
    fill.bg_color = lv_color_hex(0x078aff);
    lv_area_t base = {x + 1, y - 5, x + 9, y + 5};
    lv_draw_rect(ctx, &fill, &base);
    const lv_point_t cone[] = {{x + 8, y - 5}, {x + 17, y - 12}, {x + 17, y + 12}, {x + 8, y + 5}};
    lv_draw_polygon(ctx, &fill, cone, 4);

    if (e_badge_audio_volume() == 0)
    {
        lv_draw_line_dsc_t line;
        lv_draw_line_dsc_init(&line);
        line.color = lv_color_hex(0xff4d8d);
        line.width = 3;
        const lv_point_t cross[] = {{x + 23, y - 5}, {x + 33, y + 5}, {x + 23, y + 5}, {x + 33, y - 5}};
        lv_draw_line(ctx, &line, &cross[0], &cross[1]);
        lv_draw_line(ctx, &line, &cross[2], &cross[3]);
        return;
    }
    lv_draw_arc_dsc_t wave;
    lv_draw_arc_dsc_init(&wave);
    wave.width = 4;
    wave.rounded = true;
    const lv_point_t center = {x + 17, y};
    wave.color = lv_color_hex(0xff4d75);
    lv_draw_arc(ctx, &wave, &center, 10, 315, 45);
    wave.color = lv_color_hex(0xffbf00);
    lv_draw_arc(ctx, &wave, &center, 17, 315, 45);
}

static void volume_refresh(void)
{
    unsigned level = e_badge_audio_volume();
    lv_label_set_text_fmt(e_badge_ui_state.volume_value, "%u%%", level);
    lv_obj_invalidate(e_badge_ui_state.speaker);
}

static void volume_changed(lv_event_t *event)
{
    e_badge_audio_set_volume((uint8_t)lv_slider_get_value(lv_event_get_target(event)));
    volume_refresh();
}

static bool volume_create(void)
{
    lv_obj_t *page = e_badge_ui_state.volume_page;
    lv_obj_t *value = e_badge_ui_state.volume_value = lv_label_create(page);
    lv_obj_t *slider = e_badge_ui_state.volume_slider = lv_slider_create(page);
    lv_obj_t *low = e_badge_ui_state.volume_min = lv_label_create(page);
    lv_obj_t *high = e_badge_ui_state.volume_max = lv_label_create(page);
    lv_obj_t *speaker = e_badge_ui_state.speaker = e_badge_ui_box(page, 36, 32);
    lv_obj_t *row = e_badge_ui_state.rows[ROW_VOLUME];
    lv_obj_t *arrow = e_badge_ui_state.volume_arrow = lv_label_create(row);
    if (!value || !slider || !low || !high || !speaker || !arrow) return false;
    lv_obj_set_style_text_font(value, &lv_font_montserrat_32, 0);
    lv_obj_align(value, LV_ALIGN_TOP_MID, 0, 132);
    lv_obj_set_style_text_font(arrow, &lv_font_montserrat_16, 0);
    lv_label_set_text_static(arrow, LV_SYMBOL_RIGHT);
    lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -12, 0);
    lv_obj_set_pos(speaker, 43, 197);
    lv_obj_add_event_cb(speaker, speaker_draw, LV_EVENT_DRAW_MAIN, NULL);
    slider_style(slider, 0xff4d8d);
    lv_obj_set_size(slider, 220, 12);
    lv_obj_set_pos(slider, 91, 207);
    lv_slider_set_range(slider, 0, 100);
    lv_slider_set_value(slider, e_badge_audio_volume(), LV_ANIM_OFF);
    lv_obj_add_event_cb(slider, volume_changed, LV_EVENT_VALUE_CHANGED, NULL);
    lv_label_set_text_static(low, "0");
    lv_label_set_text_static(high, "100");
    lv_obj_set_pos(low, 91, 232);
    lv_obj_align(high, LV_ALIGN_TOP_RIGHT, -49, 232);
    volume_refresh();
    return true;
}

static void e_badge_ui_show_page(enum e_badge_page page)
{
    lv_obj_t *pages[] = {e_badge_ui_state.menu, e_badge_ui_state.function, e_badge_ui_state.settings,
                         e_badge_ui_state.theme_page, e_badge_ui_state.charge_page, e_badge_ui_state.volume_page,
                         e_badge_ui_state.recorder, e_badge_ui_state.music, e_badge_ui_state.album,
                         e_badge_ui_state.gsensor, e_badge_ui_state.friend_page, e_badge_ui_state.gnss};
    if (e_badge_ui_state.page == PAGE_GNSS && page != PAGE_GNSS) e_badge_gnss_close();
    if (e_badge_ui_state.page == PAGE_FRIEND && page != PAGE_FRIEND) friend_close();
    e_badge_ui_state.page = page;
    if (page == PAGE_THEME) brightness_sync();
    if (page == PAGE_CHARGE) charge_details(&e_badge_ui_state.reading);
    /* The menu has its own battery icon above the warning text. */
    bool menu = page == PAGE_MENU;
    bool top_readout = page == PAGE_GSENSOR || page == PAGE_GNSS;
    lv_obj_align(e_badge_ui_state.alert, LV_ALIGN_TOP_MID, 0, menu ? 50 : (top_readout ? 10 : 20));
    lv_obj_set_width(e_badge_ui_state.alert, menu ? 100 : 144);
    lv_obj_align(e_badge_ui_state.alert_text, LV_ALIGN_CENTER, menu ? 0 : 20, 0);
    if (menu) lv_obj_add_flag(e_badge_ui_state.alert_icon, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(e_badge_ui_state.alert_icon, LV_OBJ_FLAG_HIDDEN);
    for (unsigned int i = 0; i < sizeof(pages) / sizeof(pages[0]); ++i)
    {
        if (i == (unsigned int)page)
            lv_obj_clear_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
    }
}
static void e_badge_ui_apply_theme(void)
{
    const struct e_badge_palette *palette = e_badge_ui_palette();
    lv_obj_set_style_bg_color(e_badge_ui_state.root, lv_color_hex(palette->bg), 0);
    battery_colors();
    lv_obj_set_style_border_color(e_badge_ui_state.rim, lv_color_hex(palette->border), 0);
    for (int i = 0; i < 3; ++i)
    {
        lv_obj_set_style_text_color(e_badge_ui_state.titles[i], lv_color_hex(palette->ink), 0);
    }
    for (int i = 0; i < 5; ++i) {
        lv_img_set_src(e_badge_ui_state.back[i], palette->icons[E_BADGE_ICON_NAV_LEFT]);
    }
    lv_img_set_src(e_badge_ui_state.arrows[0], palette->icons[E_BADGE_ICON_NAV_LEFT]);
    lv_img_set_src(e_badge_ui_state.arrows[1], palette->icons[E_BADGE_ICON_NAV_RIGHT]);
    for (int i = 0; i < 2; ++i)
    {
        bool selected = e_badge_ui_state.night == (i == 1);
        lv_obj_set_style_border_color(e_badge_ui_state.radios[i],
                                      lv_color_hex(selected ? palette->accent : palette->muted), 0);
        lv_obj_set_style_bg_color(e_badge_ui_state.radio_dots[i], lv_color_hex(palette->accent), 0);
        if (selected)
            lv_obj_clear_flag(e_badge_ui_state.radio_dots[i], LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(e_badge_ui_state.radio_dots[i], LV_OBJ_FLAG_HIDDEN);
    }
    for (int i = 0; i < 4; ++i)
        lv_obj_set_style_text_color(e_badge_ui_state.page_titles[i], lv_color_hex(palette->ink), 0);
    lv_obj_set_style_text_color(e_badge_ui_state.volume_value, lv_color_hex(palette->ink), 0);
    lv_obj_set_style_text_color(e_badge_ui_state.volume_arrow, lv_color_hex(palette->muted), 0);
    lv_obj_set_style_text_color(e_badge_ui_state.volume_min, lv_color_hex(palette->muted), 0);
    lv_obj_set_style_text_color(e_badge_ui_state.volume_max, lv_color_hex(palette->muted), 0);
    lv_obj_set_style_bg_color(e_badge_ui_state.volume_slider,
                              lv_color_hex(e_badge_ui_state.night ? 0x82869a : 0xffffff), 0);
    lv_obj_set_style_border_color(e_badge_ui_state.volume_slider, lv_color_hex(palette->ink), 0);
    lv_obj_set_style_text_color(e_badge_ui_state.charge_arrow, lv_color_hex(palette->muted), 0);
    for (unsigned i = 0; i < SETTING_COUNT; ++i)
    {
        bool selected = is_theme_option(i) && e_badge_ui_state.night == (settings_rows[i].action == HIT_NIGHT);
        lv_obj_set_style_bg_color(e_badge_ui_state.rows[i],
                                  lv_color_hex(selected ? palette->selected : palette->card), 0);
        lv_obj_set_style_border_color(e_badge_ui_state.rows[i],
                                      lv_color_hex(selected ? palette->accent : palette->border), 0);
        lv_obj_set_style_border_width(e_badge_ui_state.rows[i], selected ? 2 : 1, 0);
        lv_obj_set_style_text_color(e_badge_ui_state.row_titles[i],
                                    lv_color_hex(settings_rows[i].action == HIT_NONE ? palette->muted : palette->ink), 0);
    }
    lv_obj_set_style_text_color(e_badge_ui_state.brightness_title, lv_color_hex(palette->ink), 0);
    lv_obj_set_style_text_color(e_badge_ui_state.brightness_value, lv_color_hex(palette->ink), 0);
    lv_obj_set_style_text_color(e_badge_ui_state.sun,
                                lv_color_hex(e_badge_ui_state.night ? 0xffce30 : 0xe59c00), 0);
    lv_obj_set_style_bg_color(e_badge_ui_state.brightness,
                              lv_color_hex(e_badge_ui_state.night ? 0x414456 : 0xffffff), 0);
    lv_obj_set_style_border_color(e_badge_ui_state.brightness, lv_color_hex(palette->ink), 0);
    lv_obj_set_style_text_color(e_badge_ui_state.font_value, lv_color_hex(palette->muted), 0);
    lv_obj_set_style_text_color(e_badge_ui_state.row_arrow, lv_color_hex(palette->muted), 0);
    e_badge_recorder_set_theme(e_badge_ui_state.night);
    e_badge_music_set_theme(e_badge_ui_state.night);
    e_badge_album_set_theme(e_badge_ui_state.night);
    e_badge_gsensor_set_theme(e_badge_ui_state.night);
    e_badge_gnss_set_theme(e_badge_ui_state.night);
    lv_obj_set_style_text_color(e_badge_ui_state.friend_status, lv_color_hex(palette->ink), 0);
    lv_obj_set_style_text_color(e_badge_ui_state.friend_name, lv_color_hex(palette->ink), 0);
    lv_obj_set_style_text_color(e_badge_ui_state.friend_address, lv_color_hex(palette->muted), 0);
    lv_obj_set_style_bg_color(e_badge_ui_state.friend_bar, lv_color_hex(palette->accent), 0);
    e_badge_ui_refresh_menu();
    lv_obj_invalidate(e_badge_ui_state.root);
}
static void e_badge_ui_input_event(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING && code != LV_EVENT_RELEASED &&
        code != LV_EVENT_PRESS_LOST)
        return;
    lv_indev_t *input = lv_indev_get_act();
    if (!input)
        return;
    lv_point_t point;
    lv_indev_get_point(input, &point);
    if (code == LV_EVENT_PRESSED)
    {
        e_badge_ui_state.active = !e_badge_ui_state.animating;
        if (!e_badge_ui_state.active)
            return;
        e_badge_ui_state.start = point;
        e_badge_ui_state.moved = e_badge_ui_state.swiping = false;
        e_badge_ui_state.pressed = e_badge_ui_hit_test(point);
        e_badge_ui_state.press_faults = e_badge_ui_state.fault_count ? e_badge_ui_state.fault_count() : 0;
        e_badge_ui_pressed_style(e_badge_ui_state.pressed);
        return;
    }
    if (!e_badge_ui_state.active)
        return;
    if (code == LV_EVENT_PRESSING)
    {
        e_badge_ui_update_drag(point);
        return;
    }
    e_badge_ui_state.active = false;
    e_badge_ui_pressed_style(HIT_NONE);
    bool fault =
        e_badge_ui_state.fault_count && e_badge_ui_state.fault_count() != e_badge_ui_state.press_faults;
    if (code == LV_EVENT_PRESS_LOST || fault)
    {
        if (e_badge_ui_state.swiping)
            e_badge_ui_animate_slide(0);
        return;
    }
    e_badge_ui_update_drag(point);
    if ((e_badge_ui_state.page == PAGE_FRIEND || e_badge_ui_state.page == PAGE_GNSS) &&
        e_badge_ui_state.start.y >= 265) {
        int up = e_badge_ui_state.start.y - point.y;
        if (up >= 40 && up > abs(point.x - e_badge_ui_state.start.x)) {
            if (e_badge_ui_state.page == PAGE_GNSS && e_badge_gnss_back()) return;
            e_badge_ui_show_page(PAGE_MENU);
            return;
        }
    }
    if (e_badge_ui_state.swiping)
    {
        int dx = point.x - e_badge_ui_state.start.x;
        e_badge_ui_animate_slide(abs(dx) >= SWIPE_COMMIT ? (dx < 0 ? 1 : -1) : 0);
        e_badge_ui_state.swiping = false;
        return;
    }
    if (e_badge_ui_state.moved || e_badge_ui_state.pressed != e_badge_ui_hit_test(point))
        return;
    switch (e_badge_ui_state.pressed)
    {
    case HIT_GNSS:
        e_badge_gnss_tap(point);
        break;
    case HIT_SEND:
        friend_send_random();
        break;
    case HIT_PREV:
        e_badge_ui_animate_slide(-1);
        break;
    case HIT_NEXT:
        e_badge_ui_animate_slide(1);
        break;
    case HIT_ENTER:
        if (e_badge_ui_state.index == 0)
        {
            e_badge_album_open();
            e_badge_ui_show_page(PAGE_ALBUM);
        }
        else if (e_badge_ui_state.index == 1)
        {
            e_badge_recorder_open();
            e_badge_ui_show_page(PAGE_RECORDER);
        }
        else if (e_badge_ui_state.index == 2)
        {
            e_badge_gsensor_open();
            e_badge_ui_show_page(PAGE_GSENSOR);
        }
        else if (e_badge_ui_state.index == 3)
        {
            e_badge_gnss_open(k_uptime_get_32());
            e_badge_ui_show_page(PAGE_GNSS);
        }
        else if (e_badge_ui_state.index == 8)
        {
            friend_open();
            e_badge_ui_friend_poll(k_uptime_get_32());
            e_badge_ui_show_page(PAGE_FRIEND);
        }
        else if (e_badge_ui_state.index == 7)
        {
            e_badge_music_open();
            e_badge_ui_show_page(PAGE_MUSIC);
        }
        else
            e_badge_ui_show_page(e_badge_ui_state.index == 4 ? PAGE_SETTINGS : PAGE_FUNCTION);
        break;
    case HIT_BACK:
        if (e_badge_ui_state.page == PAGE_GNSS && e_badge_gnss_back()) break;
        e_badge_ui_show_page((e_badge_ui_state.page == PAGE_THEME || e_badge_ui_state.page == PAGE_CHARGE ||
                              e_badge_ui_state.page == PAGE_VOLUME)
                                 ? PAGE_SETTINGS : PAGE_MENU);
        break;
    case HIT_VOLUME:
        e_badge_ui_show_page(PAGE_VOLUME);
        break;
    case HIT_CHARGE:
        e_badge_ui_show_page(PAGE_CHARGE);
        break;
    case HIT_THEME_SETTING:
        e_badge_ui_show_page(PAGE_THEME);
        break;
    case HIT_DAY:
    case HIT_NIGHT:
        e_badge_ui_state.night = e_badge_ui_state.pressed == HIT_NIGHT;
        e_badge_ui_apply_theme();
        break;
    default:
        break;
    }
}

static void e_badge_ui_recorder_back(void)
{
    e_badge_ui_show_page(PAGE_MENU);
}

static void frame_text(lv_draw_ctx_t *ctx, int left, int width, int center_y,
                       const lv_font_t *font, uint32_t color, const char *text)
{
    int top = center_y - font->line_height / 2;
    lv_area_t bounds = {left, top, left + width - 1, top + font->line_height - 1};
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init(&label);
    label.font = font;
    label.color = lv_color_hex(color);
    label.align = LV_TEXT_ALIGN_CENTER;
    lv_draw_label(ctx, &label, &bounds, text, NULL);
}

/* Draw into the existing page buffer. Five hex pairs per row fit the round LCD. */
static void draw_frame(lv_draw_ctx_t *ctx, bool tx)
{
    int top = tx ? TX_TOP : RX_TOP;
    int center = top + FRAME_H / 2;
    lv_area_t bounds = {FRAME_X, top, FRAME_X + FRAME_W - 1, top + FRAME_H - 1};
    if (!_lv_area_is_on(ctx->clip_area, &bounds)) return;
    const struct e_badge_palette *p = e_badge_ui_palette();
    const struct friend_frames *f = &friend_display.frames;
    bool active = tx && send_enabled();
    lv_draw_rect_dsc_t rect;
    lv_draw_rect_dsc_init(&rect);
    rect.radius = 18;
    rect.bg_color = lv_color_hex(active ? p->selected : p->card);
    rect.border_width = active ? 2 : 1;
    rect.border_color = lv_color_hex(active ? p->accent : p->border);
    if (active && send_pressed) rect.bg_color = rect.border_color;
    lv_draw_rect(ctx, &rect, &bounds);
    frame_text(ctx, FRAME_X + 6, 58, center, &e_badge_font_menu, p->ink, tx ? "发送" : "接收");

    const uint8_t *bytes = tx ? f->tx : f->rx;
    unsigned len = tx ? f->tx_len : f->rx_len;
    const char *hint = NULL;
    if (!tx && !len) hint = "等待数据";
    if (tx) {
        if (f->state == TX_WAIT)
            hint = friend_display.stage == FRIEND_CLIENT ? "订阅 FE62" : "准备中";
        if (f->state == TX_READY) hint = "点击发送";
        if (f->state == TX_BUSY) hint = "发送中";
        if (f->state == TX_FAILED) hint = "失败重试";
        if (f->state == TX_UNAVAILABLE) hint = "不可用";
    }
    if (hint) {
        frame_text(ctx, 124, 174, center, &e_badge_font_menu, active ? p->ink : p->muted, hint);
        return;
    }
    const lv_font_t *font = len <= 10 ? &lv_font_montserrat_16 : &lv_font_montserrat_12;
    int spacing = font->line_height + (len <= 10 ? 3 : 0);
    int rows = (len + 4) / 5;
    static const char hex[] = "0123456789ABCDEF";
    for (int row = 0; row < rows; ++row) {
        char line[15];
        unsigned pos = 0;
        for (unsigned i = row * 5; i < len && i < (row + 1) * 5U; ++i) {
            if (pos) line[pos++] = ' ';
            line[pos++] = hex[bytes[i] >> 4];
            line[pos++] = hex[bytes[i] & 15];
        }
        line[pos] = 0;
        frame_text(ctx, 124, 174, center + row * spacing - (rows - 1) * spacing / 2,
                   font, p->ink, line);
    }
}

static void draw_friend_frames(lv_event_t *event)
{
    if (!friend_has_channel(friend_display.stage)) return;
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    draw_frame(ctx, false);
    draw_frame(ctx, true);
}

static bool friend_create(void)
{
    lv_obj_t *page = e_badge_ui_state.friend_page = e_badge_ui_box(e_badge_ui_state.root, SIZE, SIZE);
    if (!page) return false;
    lv_obj_add_flag(page, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(page, e_badge_ui_input_event, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(page, draw_friend_frames, LV_EVENT_DRAW_MAIN, NULL);
    e_badge_ui_state.friend_image = lv_img_create(page);
    e_badge_ui_state.friend_status = lv_label_create(page);
    e_badge_ui_state.friend_name = lv_label_create(page);
    e_badge_ui_state.friend_address = lv_label_create(page);
    lv_obj_t *bar = e_badge_ui_state.friend_bar = e_badge_ui_box(page, 72, 6);
    if (!bar || !e_badge_ui_state.friend_image || !e_badge_ui_state.friend_status ||
        !e_badge_ui_state.friend_name || !e_badge_ui_state.friend_address) return false;
    lv_obj_clear_flag(e_badge_ui_state.friend_image, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(e_badge_ui_state.friend_image, LV_ALIGN_TOP_MID, 0, 62);
    lv_obj_set_style_text_font(e_badge_ui_state.friend_status, &e_badge_font_menu, 0);
    lv_obj_set_style_text_font(e_badge_ui_state.friend_name, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_font(e_badge_ui_state.friend_address, &lv_font_montserrat_14, 0);
    lv_obj_align(e_badge_ui_state.friend_status, LV_ALIGN_TOP_MID, 0, 186);
    lv_obj_align(e_badge_ui_state.friend_name, LV_ALIGN_TOP_MID, 0, 235);
    lv_obj_align(e_badge_ui_state.friend_address, LV_ALIGN_TOP_MID, 0, 264);
    lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 326);
    return true;
}

void e_badge_ui_friend_poll(uint32_t now)
{
    static const char *const messages[] = {
        [FRIEND_SEARCH] = "正在搜索设备", [FRIEND_FOUND] = "发现设备",
        [FRIEND_CLOSER] = "请再靠近一点",
        [FRIEND_CONNECTING] = "连接中",
        [FRIEND_EXCHANGING] = "正在交换信息", [FRIEND_SUCCESS] = "加好友成功",
        [FRIEND_CLIENT] = "蓝牙已连接",
        [FRIEND_RADIO_ERROR] = "蓝牙异常重试中",
    };
    static bool visible;
    const struct friend_view *v = friend_poll(now);
    if (!v) {
        visible = false;
        return;
    }
    bool success = friend_has_channel(v->stage);
    bool changed = !visible || v->stage != friend_display.stage ||
                   strcmp(friend_display.name, v->name) || strcmp(friend_display.address, v->address);
    if (!changed && success) {
        const struct friend_frames *prev = &friend_display.frames;
        if (prev->rx_len != v->frames.rx_len || memcmp(prev->rx, v->frames.rx, v->frames.rx_len))
            invalidate_frame(RX_TOP);
        if (prev->state != v->frames.state || prev->tx_len != v->frames.tx_len ||
            memcmp(prev->tx, v->frames.tx, v->frames.tx_len)) invalidate_frame(TX_TOP);
        friend_display.frames = v->frames;
        return;
    }
    if (!changed && friend_display.rssi == v->rssi) return;
    if (success)
        lv_label_set_text(e_badge_ui_state.friend_address, v->address);
    else if (v->name[0])
        lv_label_set_text_fmt(e_badge_ui_state.friend_address, "RSSI %d dBm", (int)v->rssi);
    else
        lv_label_set_text_static(e_badge_ui_state.friend_address, "");
    if (success != friend_has_channel(friend_display.stage)) {
        lv_obj_align(e_badge_ui_state.friend_image, LV_ALIGN_TOP_MID, 0, success ? 12 : 62);
        lv_obj_align(e_badge_ui_state.friend_status, LV_ALIGN_TOP_MID, 0, success ? 77 : 186);
        lv_obj_align(e_badge_ui_state.friend_name, LV_ALIGN_TOP_MID, 0, success ? 106 : 235);
        lv_obj_align(e_badge_ui_state.friend_address, LV_ALIGN_TOP_MID, 0, success ? 129 : 264);
        lv_obj_invalidate(e_badge_ui_state.friend_page);
    }
    friend_display = *v;
    visible = true;
    if (!changed) return;
    enum e_badge_icon_id icon = E_BADGE_ICON_FRIEND_SEARCHING;
    if (v->stage == FRIEND_CONNECTING || v->stage == FRIEND_EXCHANGING)
        icon = E_BADGE_ICON_FRIEND_BUMP;
    if (success) icon = E_BADGE_ICON_FRIEND_SUCCESS;
    lv_img_set_src(e_badge_ui_state.friend_image, e_badge_ui_palette()->icons[icon]);
    lv_label_set_text_static(e_badge_ui_state.friend_status, messages[v->stage]);
    lv_label_set_text(e_badge_ui_state.friend_name, v->name);
}

lv_obj_t *e_badge_ui_create(uint32_t (*input_fault_count)(void))
{
    if (e_badge_ui_state.root)
        return e_badge_ui_state.root;
    if (e_badge_image_init() != 0)
        return NULL;
    e_badge_ui_state.fault_count = input_fault_count;
#ifdef CONFIG_E_BADGE_NIGHT_THEME
    e_badge_ui_state.night = true;
#endif
    e_badge_ui_state.root = lv_obj_create(NULL);
    lv_obj_remove_style_all(e_badge_ui_state.root);
    lv_obj_set_size(e_badge_ui_state.root, SIZE, SIZE);

    lv_obj_set_style_bg_opa(e_badge_ui_state.root, LV_OPA_COVER, 0);
    lv_obj_clear_flag(e_badge_ui_state.root, LV_OBJ_FLAG_SCROLLABLE);

    e_badge_ui_state.menu = e_badge_ui_box(e_badge_ui_state.root, SIZE, SIZE);
    lv_obj_add_flag(e_badge_ui_state.menu, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(e_badge_ui_state.menu, e_badge_ui_input_event, LV_EVENT_ALL, NULL);
    e_badge_ui_state.rim = e_badge_ui_box(e_badge_ui_state.menu, 352, 352);
    lv_obj_set_pos(e_badge_ui_state.rim, 4, 4);
    lv_obj_set_style_radius(e_badge_ui_state.rim, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(e_badge_ui_state.rim, 1, 0);

    e_badge_ui_state.battery_icon = lv_img_create(e_badge_ui_state.menu);
    if (!e_badge_ui_state.battery_icon) return NULL;
    lv_obj_align(e_badge_ui_state.battery_icon, LV_ALIGN_TOP_MID, 34, 13);
    lv_obj_add_event_cb(e_badge_ui_state.menu, draw_cellular, LV_EVENT_DRAW_MAIN, NULL);
    e_badge_ui_state.reading.percent = BATTERY_SOC_UNKNOWN;
    e_badge_ui_state.reading.mode = UINT8_MAX;
    lv_obj_t *viewport = e_badge_ui_box(e_badge_ui_state.menu, SIZE, 224);
    lv_obj_set_pos(viewport, 0, 76);
    for (int i = 0; i < 3; ++i)
    {
        e_badge_ui_state.slides[i] = e_badge_ui_box(viewport, SLIDE_WIDTH, SLIDE_HEIGHT);
        lv_obj_set_y(e_badge_ui_state.slides[i], SLIDE_TOP);
        e_badge_ui_state.images[i] = e_badge_ui_image(e_badge_ui_state.slides[i],
                                                      e_badge_ui_palette()->icons[e_badge_ui_items[0].icon],
                                                      (SLIDE_WIDTH - 144) / 2, 0);
        e_badge_ui_state.titles[i] = lv_label_create(e_badge_ui_state.slides[i]);
        lv_obj_set_style_text_font(e_badge_ui_state.titles[i], &e_badge_font_menu, 0);
        lv_obj_clear_flag(e_badge_ui_state.titles[i], LV_OBJ_FLAG_CLICKABLE);
    }
    e_badge_ui_state.arrows[0] =
        e_badge_ui_image(e_badge_ui_state.menu, e_badge_ui_palette()->icons[E_BADGE_ICON_NAV_LEFT], 28, 140);
    e_badge_ui_state.arrows[1] = e_badge_ui_image(
        e_badge_ui_state.menu, e_badge_ui_palette()->icons[E_BADGE_ICON_NAV_RIGHT], 284, 140);
    for (int i = 0; i < MENU_COUNT; ++i)
    {
        e_badge_ui_state.dots[i] = e_badge_ui_box(e_badge_ui_state.menu, 7, 7);
        lv_obj_set_style_radius(e_badge_ui_state.dots[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(e_badge_ui_state.dots[i], LV_OPA_COVER, 0);
    }
    e_badge_ui_state.function = e_badge_ui_box(e_badge_ui_state.root, SIZE, SIZE);
    e_badge_ui_state.settings = e_badge_ui_box(e_badge_ui_state.root, SIZE, SIZE);
    e_badge_ui_state.theme_page = e_badge_ui_box(e_badge_ui_state.root, SIZE, SIZE);
    e_badge_ui_state.charge_page = e_badge_ui_box(e_badge_ui_state.root, SIZE, SIZE);
    e_badge_ui_state.volume_page = e_badge_ui_box(e_badge_ui_state.root, SIZE, SIZE);
    if (!e_badge_ui_state.volume_page) return NULL;
    lv_obj_t *pages[] = {e_badge_ui_state.function, e_badge_ui_state.settings,
                         e_badge_ui_state.theme_page, e_badge_ui_state.charge_page, e_badge_ui_state.volume_page};
    for (unsigned i = 0; i < sizeof(pages) / sizeof(pages[0]); ++i)
    {
        lv_obj_add_flag(pages[i], LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_event_cb(pages[i], e_badge_ui_input_event, LV_EVENT_ALL, NULL);
        e_badge_ui_state.back[i] =
            e_badge_ui_image(pages[i], e_badge_ui_palette()->icons[E_BADGE_ICON_NAV_LEFT], 44, 44);
    }
    const char *page_names[] = {"设置", "显示与亮度", "电池", "音量"};
    for (unsigned i = 0; i < sizeof(page_names) / sizeof(page_names[0]); ++i)
    {
        e_badge_ui_state.page_titles[i] = lv_label_create(pages[i + 1]);
        lv_obj_set_style_text_font(e_badge_ui_state.page_titles[i], &e_badge_font_menu, 0);
        lv_label_set_text(e_badge_ui_state.page_titles[i], page_names[i]);
        lv_obj_align(e_badge_ui_state.page_titles[i], LV_ALIGN_TOP_MID, 0, 53);
    }
    const char *fields[] = {"电量", "电压", "电流", "阶段"};
    for (int i = 0; i < 4; ++i)
    {
        lv_obj_t *key = lv_label_create(e_badge_ui_state.charge_page);
        lv_obj_t *value = lv_label_create(e_badge_ui_state.charge_page);
        if (!key || !value) return NULL;
        e_badge_ui_state.charge_labels[i] = key;
        e_badge_ui_state.charge_values[i] = value;
        lv_obj_set_style_text_font(key, &e_badge_font_menu, 0);
        lv_obj_set_style_text_font(value, i == 3 ? &e_badge_font_menu : &lv_font_montserrat_16, 0);
        lv_label_set_text_static(key, fields[i]);
        lv_label_set_text_static(value, "--");
        lv_obj_align(key, LV_ALIGN_LEFT_MID, 70, -60 + i * 47);
        lv_obj_align(value, LV_ALIGN_RIGHT_MID, -70, -60 + i * 47);
    }
    for (unsigned i = 0; i < SETTING_COUNT; ++i)
    {
        bool theme_option = is_theme_option(i);
        lv_obj_t *parent = theme_option ? e_badge_ui_state.theme_page : e_badge_ui_state.settings;
        lv_obj_t *row = e_badge_ui_box(parent, settings_rows[i].width, settings_rows[i].height);
        if (!row) return NULL;
        e_badge_ui_state.rows[i] = row;
        lv_obj_set_pos(row, settings_rows[i].x, settings_rows[i].y);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(row, 16, 0);
        e_badge_ui_state.row_titles[i] = lv_label_create(row);
        lv_obj_set_style_text_font(e_badge_ui_state.row_titles[i], &e_badge_font_menu, 0);
        lv_label_set_text_static(e_badge_ui_state.row_titles[i], settings_rows[i].title);
        lv_obj_align(e_badge_ui_state.row_titles[i], LV_ALIGN_LEFT_MID, 18, 0);
        if (theme_option)
        {
            int option = settings_rows[i].action == HIT_NIGHT;
            e_badge_ui_state.radios[option] = e_badge_ui_box(row, 20, 20);
            lv_obj_align(e_badge_ui_state.radios[option], LV_ALIGN_RIGHT_MID, -18, 0);
            lv_obj_set_style_radius(e_badge_ui_state.radios[option], LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_border_width(e_badge_ui_state.radios[option], 2, 0);
            e_badge_ui_state.radio_dots[option] = e_badge_ui_box(e_badge_ui_state.radios[option], 10, 10);
            lv_obj_center(e_badge_ui_state.radio_dots[option]);
            lv_obj_set_style_radius(e_badge_ui_state.radio_dots[option], LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_opa(e_badge_ui_state.radio_dots[option], LV_OPA_COVER, 0);
        }
    }
    if (!brightness_create(e_badge_ui_state.theme_page) || !volume_create()) return NULL;
    e_badge_ui_state.font_value = lv_label_create(e_badge_ui_state.rows[ROW_FONT]);
    lv_obj_set_style_text_font(e_badge_ui_state.font_value, &e_badge_font_menu, 0);
    lv_label_set_text(e_badge_ui_state.font_value, "待开放");
    lv_obj_align(e_badge_ui_state.font_value, LV_ALIGN_RIGHT_MID, -18, 0);
    e_badge_ui_state.row_arrow = lv_label_create(e_badge_ui_state.rows[ROW_DISPLAY]);
    lv_obj_set_style_text_font(e_badge_ui_state.row_arrow, &lv_font_montserrat_16, 0);
    lv_label_set_text(e_badge_ui_state.row_arrow, LV_SYMBOL_RIGHT);
    lv_obj_align(e_badge_ui_state.row_arrow, LV_ALIGN_RIGHT_MID, -12, 0);
    e_badge_ui_state.charge_arrow = lv_label_create(e_badge_ui_state.rows[ROW_BATTERY]);
    if (!e_badge_ui_state.charge_arrow) return NULL;
    lv_obj_set_style_text_font(e_badge_ui_state.charge_arrow, &lv_font_montserrat_16, 0);
    lv_label_set_text_static(e_badge_ui_state.charge_arrow, LV_SYMBOL_RIGHT);
    lv_obj_align(e_badge_ui_state.charge_arrow, LV_ALIGN_RIGHT_MID, -12, 0);
    e_badge_ui_state.recorder =
        e_badge_recorder_create(e_badge_ui_state.root, e_badge_ui_recorder_back, input_fault_count);
    e_badge_ui_state.music = e_badge_music_create(e_badge_ui_state.root, e_badge_ui_recorder_back,
                                                input_fault_count);
    e_badge_ui_state.album = e_badge_album_create(e_badge_ui_state.root, e_badge_ui_recorder_back,
                                                input_fault_count);
    if (!e_badge_ui_state.album) { return NULL; }
    e_badge_ui_state.gsensor = e_badge_gsensor_create(e_badge_ui_state.root, e_badge_ui_recorder_back,
                                                      input_fault_count);
    if (!e_badge_ui_state.gsensor) return NULL;
    if (!friend_create()) return NULL;
    e_badge_ui_state.gnss = e_badge_gnss_create(e_badge_ui_state.root, e_badge_ui_input_event);
    if (!e_badge_ui_state.gnss) return NULL;
    lv_obj_t *alert = e_badge_ui_state.alert = e_badge_ui_box(e_badge_ui_state.root, 100, 26);
    if (!alert) return NULL;
    lv_obj_add_flag(alert, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *text = e_badge_ui_state.alert_text = lv_label_create(alert);
    lv_obj_t *icon = e_badge_ui_state.alert_icon = lv_img_create(alert);
    if (!text || !icon) return NULL;
    lv_obj_align(icon, LV_ALIGN_LEFT_MID, 5, 0);
    lv_obj_add_flag(icon, LV_OBJ_FLAG_HIDDEN);
    lv_obj_center(text);
    lv_obj_set_style_text_font(text, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(text, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(alert, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(alert, 12, 0);
    lv_obj_align(alert, LV_ALIGN_TOP_MID, 0, 50);
    e_badge_ui_apply_theme();
    return e_badge_ui_state.root;
}
