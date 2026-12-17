#include "music_player_ui.h"

LV_FONT_DECLARE(music_player_font_title);
LV_FONT_DECLARE(music_player_font_song);
LV_FONT_DECLARE(music_player_font_artist);

static lv_obj_t *progress, *knob, *elapsed, *duration, *artist, *play_icon;
static lv_obj_t *controls[3];

#define MUSIC_PLAYER_SIZE 360
#define MUSIC_PLAYER_FACE_INSET 4
#define MUSIC_PLAYER_MINT 0xa2eac5
#define MUSIC_PLAYER_WHITE 0xf1faf5
#define MUSIC_PLAYER_FACE 0x131c18
#define MUSIC_PLAYER_BUTTON 0x22372d

static void music_player_draw_background(lv_event_t *event)
{
    lv_draw_ctx_t *draw = lv_event_get_draw_ctx(event);
    lv_draw_rect_dsc_t dot;

    lv_draw_rect_dsc_init(&dot);
    dot.bg_color = lv_color_hex(0x383b3f);
    dot.bg_opa = LV_OPA_COVER;
    dot.radius = LV_RADIUS_CIRCLE;
    for (int y = 8; y < MUSIC_PLAYER_SIZE; y += 15)
    {
        for (int x = 8; x < MUSIC_PLAYER_SIZE; x += 15)
        {
            lv_area_t point = {x, y, x + 1, y + 1};
            lv_draw_rect(draw, &dot, &point);
        }
    }
}

static lv_obj_t *music_player_shape(lv_obj_t *parent, int width, int height,
                                    uint32_t color, int radius)
{
    lv_obj_t *object = lv_obj_create(parent);

    lv_obj_remove_style_all(object);
    lv_obj_set_size(object, width, height);
    lv_obj_set_style_bg_color(object, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(object, radius, 0);
    lv_obj_clear_flag(object, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return object;
}

static lv_obj_t *music_player_label(lv_obj_t *parent, const char *text,
                                    const lv_font_t *font, int top, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);

    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(label, text);
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, top);
    return label;
}

static void music_player_clicked(lv_event_t *event)
{
    enum music_player_command command = lv_event_get_user_data(event) ? MUSIC_RESTART : MUSIC_TOGGLE;
    (void)music_player_service_action(command);
}

static lv_obj_t *music_player_control(lv_obj_t *parent, int center_x, int center_y,
                                 int size, bool primary, const char *symbol)
{
    lv_obj_t *control = music_player_shape(parent, size, size,
        primary ? MUSIC_PLAYER_MINT : MUSIC_PLAYER_BUTTON, LV_RADIUS_CIRCLE);
    lv_obj_set_pos(control, center_x - size / 2,
                   center_y - size / 2);
    lv_obj_add_flag(control, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(control, music_player_clicked, LV_EVENT_CLICKED, primary ? NULL : (void *)1);
    lv_obj_t *icon = lv_label_create(control);

    lv_obj_set_style_text_font(icon, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(primary ? 0x103a28 : MUSIC_PLAYER_WHITE), 0);
    lv_label_set_text(icon, symbol);
    lv_obj_align(icon, LV_ALIGN_CENTER, primary ? 1 : 0, 0);
    if (primary) play_icon = icon;
    return control;
}

lv_obj_t *music_player_ui_create(void)
{
    lv_obj_t *screen = lv_obj_create(NULL);

    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, MUSIC_PLAYER_SIZE, MUSIC_PLAYER_SIZE);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x191a1e), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(screen, music_player_draw_background, LV_EVENT_DRAW_MAIN, NULL);

    lv_obj_t *face = music_player_shape(screen, 352, 352, MUSIC_PLAYER_FACE, LV_RADIUS_CIRCLE);
    lv_obj_set_pos(face, MUSIC_PLAYER_FACE_INSET, MUSIC_PLAYER_FACE_INSET);
    lv_obj_set_style_border_width(face, 1, 0);
    lv_obj_set_style_border_color(face, lv_color_hex(0x385044), 0);
    /* Content uses screen coordinates so the decorative border cannot shift it. */
    lv_obj_set_style_pad_all(face, 0, 0);

    music_player_label(screen, "音乐播放器", &music_player_font_title, 40, MUSIC_PLAYER_WHITE);

    /* Keep the cover empty until the media/ID3 stage. No placeholder artwork. */
    lv_obj_t *cover = music_player_shape(screen, 110, 110, 0x273f49, 21);
    lv_obj_align(cover, LV_ALIGN_TOP_MID, 0, 63);
    music_player_label(screen, "Always Online", &music_player_font_song, 185, MUSIC_PLAYER_WHITE);
    artist = music_player_label(screen, "准备中", &music_player_font_artist, 212, 0x9fb8b1);

    /* Read-only progress reflects PCM playback; seeking is a later stage. */
    progress = lv_bar_create(screen);
    lv_obj_remove_style_all(progress);
    lv_obj_set_size(progress, 214, 4);
    lv_obj_set_pos(progress, 73, 241);
    lv_obj_set_style_radius(progress, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(progress, lv_color_hex(0x3a4d43), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(progress, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(progress, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(progress, lv_color_hex(MUSIC_PLAYER_MINT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(progress, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_bar_set_range(progress, 0, 214);
    lv_bar_set_value(progress, 0, LV_ANIM_OFF);
    lv_obj_clear_flag(progress, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    knob = music_player_shape(screen, 10, 10, MUSIC_PLAYER_MINT, LV_RADIUS_CIRCLE);
    lv_obj_set_pos(knob, 73 - 5, 238);

    elapsed = music_player_label(screen, "0:00", &lv_font_montserrat_12, 253, 0xdfc28b);
    lv_obj_align(elapsed, LV_ALIGN_TOP_LEFT, 73, 253);
    duration = music_player_label(screen, "0:00", &lv_font_montserrat_12, 253, 0xdfc28b);
    lv_obj_align(duration, LV_ALIGN_TOP_RIGHT, -(73), 253);

    controls[0] = music_player_control(screen, 122, 298, 43, false, LV_SYMBOL_PREV);
    controls[1] = music_player_control(screen, 180, 298, 54, true, LV_SYMBOL_PLAY);
    controls[2] = music_player_control(screen, 238, 298, 43, false, LV_SYMBOL_NEXT);
    return screen;
}

void music_player_ui_update(const struct music_player_state *state)
{
    if (state->phase == MUSIC_LOADING) lv_label_set_text(artist, "准备中");
    else if (state->phase == MUSIC_IMPORTING) lv_label_set_text_fmt(artist, "导入中 %u%%", (unsigned)state->progress);
    else if (state->error) lv_label_set_text_fmt(artist, "错误:%d", state->error);
    else if (!state->ready) lv_label_set_text(artist, "待导入");
    else lv_label_set_text(artist, "林俊杰");
    lv_obj_align(artist, LV_ALIGN_TOP_MID, 0, 212);
    uint32_t seconds = state->elapsed_ms / 1000;
    lv_label_set_text_fmt(elapsed, "%u:%02u", (unsigned)(seconds/60), (unsigned)(seconds%60));
    seconds = state->duration_ms / 1000;
    lv_label_set_text_fmt(duration, "%u:%02u", (unsigned)(seconds/60), (unsigned)(seconds%60));
    lv_obj_align(duration, LV_ALIGN_TOP_RIGHT, -73, 253);
    uint32_t value = state->duration_ms ? (uint64_t)state->elapsed_ms * 214 / state->duration_ms : 0;
    if (value > 214) value = 214;
    lv_bar_set_value(progress, value, LV_ANIM_OFF);
    lv_obj_set_x(knob, 73+(int)value-5);
    lv_label_set_text(play_icon, state->phase == MUSIC_PLAYING ? LV_SYMBOL_STOP : LV_SYMBOL_PLAY);
    for (unsigned i=0; i<3; ++i) {
        if (state->ready && state->phase != MUSIC_IMPORTING) lv_obj_clear_state(controls[i], LV_STATE_DISABLED);
        else lv_obj_add_state(controls[i], LV_STATE_DISABLED);
        lv_obj_set_style_opa(controls[i], state->ready ? LV_OPA_COVER : LV_OPA_50, 0);
    }
}
