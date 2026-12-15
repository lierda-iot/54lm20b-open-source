#include "e_badge_music.h"
#include "e_badge_icons.h"
#include "music_player_service.h"
#include <stdio.h>
#include <errno.h>
#include <string.h>
LV_FONT_DECLARE(e_badge_font_music);

#define MUSIC_BACK 100U
static struct
{
    lv_obj_t *root, *rim, *title, *artist, *disc, *bar, *elapsed, *duration;
    lv_obj_t *back, *buttons[4], *images[4];
    struct music_player_state state;
    void (*leave)(void);
    uint32_t (*fault_count)(void);
    uint32_t press_faults;
    bool night, have_state;
} e_badge_music;

static const lv_img_dsc_t *e_badge_music_icon(enum e_badge_icon_id id)
{
    return (e_badge_music.night ? e_badge_icons_night : e_badge_icons_day)[id];
}
static lv_color_t e_badge_music_ink(void)
{
    return lv_color_hex(e_badge_music.night ? 0xf5f3ff : 0x161823);
}
static lv_obj_t *e_badge_music_box(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}
static lv_obj_t *e_badge_music_label(lv_obj_t *parent, const char *text, int x, int y, int w)
{
    lv_obj_t *obj = lv_label_create(parent);
    lv_obj_set_style_text_font(obj, &e_badge_font_music, 0);
    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_width(obj, w);
    lv_label_set_text(obj, text);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}
static void e_badge_music_text(lv_obj_t *obj, const char *text)
{
    if (strcmp(lv_label_get_text(obj), text))
        lv_label_set_text(obj, text);
}
static lv_obj_t *e_badge_music_image(lv_obj_t *parent, enum e_badge_icon_id id)
{
    lv_obj_t *obj = lv_img_create(parent);
    lv_img_set_src(obj, e_badge_music_icon(id));
    lv_obj_center(obj);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}
static void e_badge_music_click(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_PRESSED)
    {
        e_badge_music.press_faults = e_badge_music.fault_count ? e_badge_music.fault_count() : 0;
        return;
    }
    if (code != LV_EVENT_CLICKED ||
        (e_badge_music.fault_count && e_badge_music.press_faults != e_badge_music.fault_count()))
        return;
    unsigned command = (uintptr_t)lv_event_get_user_data(event);
    if (command == MUSIC_BACK)
    {
        (void)music_player_service_action(MUSIC_STOP);
        if (e_badge_music.leave)
            e_badge_music.leave();
    }
    else if (command == MUSIC_LOOP ||
             (e_badge_music.state.ready && e_badge_music.state.phase != MUSIC_IMPORTING))
        (void)music_player_service_action((enum music_player_command)command);
}
static lv_obj_t *e_badge_music_button(lv_obj_t *parent, int x, int y, int w, int h, unsigned command)
{
    lv_obj_t *obj = e_badge_music_box(parent, x, y, w, h);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj, e_badge_music_click, LV_EVENT_ALL, (void *)(uintptr_t)command);
    return obj;
}
static void e_badge_music_refresh(void)
{
    char text[80];
    const struct music_player_state *state = &e_badge_music.state;
    e_badge_music_text(e_badge_music.title, state->ready ? "Always Online" : "音乐播放器");
    if (state->phase == MUSIC_LOADING)
        snprintf(text, sizeof(text), "准备中");
    else if (state->phase == MUSIC_IMPORTING)
        snprintf(text, sizeof(text), "导入中 %u%%", (unsigned)state->progress);
    else if (state->error)
        snprintf(text, sizeof(text), state->error == -EBUSY ? "音频忙，请稍候" : "错误 (%d)", state->error);
    else if (!state->ready)
        snprintf(text, sizeof(text), "请通过 USB 导入音乐");
    else if (state->phase == MUSIC_PAUSED)
        snprintf(text, sizeof(text), "林俊杰 · 已暂停");
    else
        snprintf(text, sizeof(text), "林俊杰");
    e_badge_music_text(e_badge_music.artist, text);
    unsigned seconds = state->elapsed_ms / 1000U;
    snprintf(text, sizeof(text), "%u:%02u", seconds / 60U, seconds % 60U);
    e_badge_music_text(e_badge_music.elapsed, text);
    seconds = state->duration_ms / 1000U;
    snprintf(text, sizeof(text), "%u:%02u", seconds / 60U, seconds % 60U);
    e_badge_music_text(e_badge_music.duration, text);
    unsigned percent = state->duration_ms ? (uint64_t)state->elapsed_ms * 100U / state->duration_ms : 0;
    lv_bar_set_value(e_badge_music.bar, percent > 100U ? 100U : percent, LV_ANIM_OFF);
    lv_img_set_src(e_badge_music.images[1],
                   e_badge_music_icon(state->phase == MUSIC_PLAYING ? E_BADGE_ICON_MEDIA_PAUSE
                                                                    : E_BADGE_ICON_MEDIA_PLAY));
    for (unsigned i = 0; i < 4; ++i)
        lv_obj_set_style_opa(e_badge_music.buttons[i], (state->ready || i == 3) ? LV_OPA_COVER : LV_OPA_50,
                             0);
    lv_obj_set_style_border_width(e_badge_music.buttons[3], state->repeat ? 2 : 0, 0);
}
void e_badge_music_set_theme(bool night)
{
    if (!e_badge_music.root)
        return;
    e_badge_music.night = night;
    lv_obj_set_style_bg_color(e_badge_music.root, lv_color_hex(night ? 0x090617 : 0xfffdf8), 0);
    lv_obj_set_style_border_color(e_badge_music.rim, lv_color_hex(night ? 0x25203c : 0xe8e3d8), 0);
    lv_obj_t *labels[] = {e_badge_music.title, e_badge_music.artist, e_badge_music.elapsed,
                          e_badge_music.duration};
    for (unsigned i = 0; i < 4; ++i)
        lv_obj_set_style_text_color(labels[i], e_badge_music_ink(), 0);
    lv_img_set_src(e_badge_music.back, e_badge_music_icon(E_BADGE_ICON_NAV_LEFT));
    lv_img_set_src(e_badge_music.disc, e_badge_music_icon(E_BADGE_ICON_MUSIC_DISC));
    enum e_badge_icon_id icons[] = {E_BADGE_ICON_MUSIC_PREV, E_BADGE_ICON_MEDIA_PLAY, E_BADGE_ICON_MUSIC_NEXT,
                                    E_BADGE_ICON_MUSIC_LOOP};
    for (unsigned i = 0; i < 4; ++i)
        lv_img_set_src(e_badge_music.images[i], e_badge_music_icon(icons[i]));
    lv_obj_set_style_bg_color(e_badge_music.bar, lv_color_hex(night ? 0x25203c : 0xe8e3d8), LV_PART_MAIN);
    e_badge_music_refresh();
}
void e_badge_music_open(void)
{
    e_badge_music_refresh();
}
void e_badge_music_poll(uint32_t now)
{
    (void)now;
    struct music_player_state state;
    music_player_service_snapshot(&state);
    bool changed = !e_badge_music.have_state || state.phase != e_badge_music.state.phase ||
                   state.ready != e_badge_music.state.ready || state.error != e_badge_music.state.error ||
                   state.progress != e_badge_music.state.progress ||
                   state.repeat != e_badge_music.state.repeat ||
                   state.elapsed_ms / 1000U != e_badge_music.state.elapsed_ms / 1000U ||
                   state.duration_ms != e_badge_music.state.duration_ms;
    e_badge_music.state = state;
    e_badge_music.have_state = true;
    if (changed)
        e_badge_music_refresh();
}
lv_obj_t *e_badge_music_create(lv_obj_t *parent, void (*back)(void), uint32_t (*fault_count)(void))
{
    if (e_badge_music.root)
        return e_badge_music.root;
    e_badge_music.leave = back;
    e_badge_music.fault_count = fault_count;
    e_badge_music.root = e_badge_music_box(parent, 0, 0, 360, 360);
    lv_obj_add_flag(e_badge_music.root, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(e_badge_music.root, LV_OPA_COVER, 0);
    e_badge_music.rim = e_badge_music_box(e_badge_music.root, 4, 4, 352, 352);
    lv_obj_set_style_radius(e_badge_music.rim, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(e_badge_music.rim, 1, 0);
    e_badge_music.title = e_badge_music_label(e_badge_music.root, "音乐播放器", 98, 54, 190);
    e_badge_music.disc = e_badge_music_image(e_badge_music.root, E_BADGE_ICON_MUSIC_DISC);
    lv_obj_set_align(e_badge_music.disc, LV_ALIGN_TOP_LEFT);
    lv_obj_set_pos(e_badge_music.disc, 124, 91);
    e_badge_music.artist = e_badge_music_label(e_badge_music.root, "准备中", 50, 209, 260);
    e_badge_music.bar = lv_bar_create(e_badge_music.root);
    lv_obj_remove_style_all(e_badge_music.bar);
    lv_obj_set_pos(e_badge_music.bar, 80, 239);
    lv_obj_set_size(e_badge_music.bar, 200, 4);
    lv_obj_clear_flag(e_badge_music.bar, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(e_badge_music.bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(e_badge_music.bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(e_badge_music.bar, lv_color_hex(0xff4d8d), LV_PART_INDICATOR);
    lv_bar_set_range(e_badge_music.bar, 0, 100);
    e_badge_music.elapsed = e_badge_music_label(e_badge_music.root, "0:00", 80, 245, 60);
    e_badge_music.duration = e_badge_music_label(e_badge_music.root, "0:00", 220, 245, 60);
    lv_obj_set_style_text_font(e_badge_music.elapsed, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_font(e_badge_music.duration, &lv_font_montserrat_12, 0);
    unsigned commands[] = {MUSIC_RESTART, MUSIC_PAUSE, MUSIC_RESTART, MUSIC_LOOP};
    enum e_badge_icon_id icons[] = {E_BADGE_ICON_MUSIC_PREV, E_BADGE_ICON_MEDIA_PLAY, E_BADGE_ICON_MUSIC_NEXT,
                                    E_BADGE_ICON_MUSIC_LOOP};
    for (unsigned i = 0; i < 4; ++i)
    {
        e_badge_music.buttons[i] =
            e_badge_music_button(e_badge_music.root, 60 + (int)i * 64, 266, 48, 48, commands[i]);
        lv_obj_set_style_radius(e_badge_music.buttons[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_color(e_badge_music.buttons[i], lv_color_hex(0xff4d8d), 0);
        e_badge_music.images[i] = e_badge_music_image(e_badge_music.buttons[i], icons[i]);
    }
    lv_obj_t *back_button = e_badge_music_button(e_badge_music.root, 44, 44, 48, 48, MUSIC_BACK);
    e_badge_music.back = e_badge_music_image(back_button, E_BADGE_ICON_NAV_LEFT);
    lv_obj_t *home = e_badge_music_button(e_badge_music.root, 132, 322, 96, 30, MUSIC_BACK);
    lv_obj_t *bar = e_badge_music_box(home, 14, 10, 68, 6);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0xff4d8d), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, 0);
    e_badge_music_set_theme(false);
    return e_badge_music.root;
}
