#include "audio_recorder_ui.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

LV_FONT_DECLARE(audio_recorder_font_title);
LV_FONT_DECLARE(audio_recorder_font_body);
LV_FONT_DECLARE(audio_recorder_font_time);
LV_FONT_DECLARE(audio_recorder_font_button);

#define AUDIO_RECORDER_IDLE_BUTTON 0x9fe9c4
#define AUDIO_RECORDER_ACTIVE_BUTTON 0xffb3ab

static struct audio_recorder_state audio_recorder_model;
static struct audio_recorder_actions audio_recorder_callbacks;
static lv_obj_t *audio_recorder_face;
static lv_obj_t *audio_recorder_status;
static lv_obj_t *audio_recorder_status_dot;
static lv_obj_t *audio_recorder_diagnostic;
static lv_obj_t *audio_recorder_time;
static lv_obj_t *audio_recorder_progress;
static lv_obj_t *audio_recorder_button;
static lv_obj_t *audio_recorder_button_icon;
static lv_obj_t *audio_recorder_button_text;
static lv_obj_t *audio_recorder_history_button;
static lv_obj_t *audio_recorder_history_list;
static lv_obj_t *audio_recorder_history_note;
static lv_obj_t *audio_recorder_history_back;
static lv_obj_t *audio_recorder_delete_modal;
static uint32_t audio_recorder_delete_id;
static bool audio_recorder_close_modal;
static bool audio_recorder_input_available;
static bool audio_recorder_history_visible;
static int audio_recorder_requested_view = -1;
static uint32_t audio_recorder_rendered_generation;
static uint32_t audio_recorder_last_animation;
static struct
{
    uint32_t id;
    lv_obj_t *row;
    lv_obj_t *control;
    lv_obj_t *trash;
    lv_obj_t *icon;
    lv_obj_t *bars[3];
} audio_recorder_rows[AUDIO_RECORDER_MAX_CLIPS];

static void audio_recorder_render_main(void);
static void audio_recorder_render_history(void);
static void audio_recorder_refresh(void);

static void audio_recorder_draw_background(lv_event_t *event)
{
    lv_draw_ctx_t *draw = lv_event_get_draw_ctx(event);
    lv_draw_rect_dsc_t dot;

    lv_draw_rect_dsc_init(&dot);
    dot.bg_color = lv_color_hex(0x393c3c);
    dot.bg_opa = LV_OPA_COVER;
    dot.radius = LV_RADIUS_CIRCLE;
    for (int y = 8; y < 360; y += 15)
    {
        for (int x = 6; x < 360; x += 15)
        {
            int dx = x - 180;
            int dy = y - 180;

            if (dx * dx + dy * dy > 177 * 177)
            {
                lv_area_t point = {x, y, x + 1, y + 1};

                lv_draw_rect(draw, &dot, &point);
            }
        }
    }
}

static lv_obj_t *audio_recorder_label(lv_obj_t *parent, const char *text,
                                     const lv_font_t *font, int y, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);

    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_label_set_text(label, text);
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
    return label;
}

static void audio_recorder_enable(lv_obj_t *object, bool enabled)
{
    if (enabled)
    {
        lv_obj_clear_state(object, LV_STATE_DISABLED);
    }
    else
    {
        lv_obj_add_state(object, LV_STATE_DISABLED);
    }
}

static const char *audio_recorder_status_text(void)
{
    static char error_text[80];

    if (!audio_recorder_input_available)
    {
        return "触摸不可用";
    }
    switch (audio_recorder_model.phase)
    {
    case AUDIO_RECORDER_INITIALIZING: return "初始化";
    case AUDIO_RECORDER_STARTING: return "准备中";
    case AUDIO_RECORDER_RECORDING: return "录音中";
    case AUDIO_RECORDER_STOPPING: return "停止中";
    case AUDIO_RECORDER_SAVING: return "保存中";
    case AUDIO_RECORDER_LOADING: return "读取中";
    case AUDIO_RECORDER_PLAYING: return "播放中";
    case AUDIO_RECORDER_DELETING: return "删除中";
    case AUDIO_RECORDER_DELETE_ERROR:
        snprintf(error_text, sizeof(error_text), "删除失败 %d", audio_recorder_model.error);
        return error_text;
    case AUDIO_RECORDER_SAVE_ERROR:
        snprintf(error_text, sizeof(error_text), "保存失败 %d", audio_recorder_model.error);
        return error_text;
    case AUDIO_RECORDER_ERROR:
    {
        const char *reason = "操作失败";

        switch (audio_recorder_model.storage_error_stage)
        {
        case AUDIO_RECORDER_STORAGE_DEVICE: reason = "闪存未就绪"; break;
        case AUDIO_RECORDER_STORAGE_PARTITION: reason = "闪存分区失败"; break;
        case AUDIO_RECORDER_STORAGE_IDENTITY: reason = "闪存识别失败"; break;
        case AUDIO_RECORDER_STORAGE_LAYOUT: reason = "闪存布局失败"; break;
        case AUDIO_RECORDER_STORAGE_HISTORY: reason = "历史读取失败"; break;
        default: break;
        }
        snprintf(error_text, sizeof(error_text), "%s %d", reason, audio_recorder_model.error);
        return error_text;
    }
    default: return audio_recorder_model.free_slots == 0U ? "存储已满" : "待机";
    }
}

static void audio_recorder_action_error(int error)
{
    if (error != 0)
    {
        audio_recorder_model.error = error;
        audio_recorder_model.phase = AUDIO_RECORDER_ERROR;
    }
}

static void audio_recorder_record_clicked(lv_event_t *event)
{
    (void)event;
    int ret = -ENOTSUP;

    if (!audio_recorder_input_available)
    {
        return;
    }
    if (audio_recorder_model.phase == AUDIO_RECORDER_RECORDING && audio_recorder_callbacks.stop != NULL)
    {
        ret = audio_recorder_callbacks.stop(audio_recorder_callbacks.context);
        if (ret == 0)
        {
            audio_recorder_model.phase = AUDIO_RECORDER_STOPPING;
        }
    }
    else if (audio_recorder_model.phase == AUDIO_RECORDER_SAVE_ERROR &&
             audio_recorder_callbacks.retry_save != NULL)
    {
        ret = audio_recorder_callbacks.retry_save(audio_recorder_callbacks.context);
        if (ret == 0)
        {
            audio_recorder_model.phase = AUDIO_RECORDER_SAVING;
        }
    }
    else if (audio_recorder_state_can_start(&audio_recorder_model) && audio_recorder_callbacks.start != NULL)
    {
        ret = audio_recorder_callbacks.start(audio_recorder_callbacks.context);
        if (ret == 0)
        {
            audio_recorder_model.phase = AUDIO_RECORDER_STARTING;
            audio_recorder_model.recorded_bytes = 0;
        }
    }
    audio_recorder_action_error(ret);
    audio_recorder_refresh();
}

static void audio_recorder_history_clicked(lv_event_t *event)
{
    (void)event;
    if (audio_recorder_state_can_browse(&audio_recorder_model))
    {
        audio_recorder_requested_view = 1;
    }
}

static void audio_recorder_back_clicked(lv_event_t *event)
{
    (void)event;
    if (audio_recorder_callbacks.stop_play != NULL &&
        (audio_recorder_model.phase == AUDIO_RECORDER_PLAYING ||
         audio_recorder_model.phase == AUDIO_RECORDER_LOADING))
    {
        int ret = audio_recorder_callbacks.stop_play(audio_recorder_callbacks.context);

        if (ret != 0)
        {
            audio_recorder_action_error(ret);
            audio_recorder_refresh();
            return;
        }
        audio_recorder_model.phase = AUDIO_RECORDER_STOPPING;
    }
    audio_recorder_requested_view = 0;
}

static void audio_recorder_play_clicked(lv_event_t *event)
{
    unsigned int index = (unsigned int)(uintptr_t)lv_event_get_user_data(event);

    if (index >= audio_recorder_model.count || !audio_recorder_input_available ||
        !audio_recorder_state_can_browse(&audio_recorder_model))
    {
        return;
    }
    uint32_t id = audio_recorder_rows[index].id;
    bool same = audio_recorder_model.playing_id == id &&
                (audio_recorder_model.phase == AUDIO_RECORDER_PLAYING ||
                 audio_recorder_model.phase == AUDIO_RECORDER_LOADING);
    int ret = -ENOTSUP;

    if (same && audio_recorder_callbacks.stop_play != NULL)
    {
        ret = audio_recorder_callbacks.stop_play(audio_recorder_callbacks.context);
        if (ret == 0)
        {
            audio_recorder_model.phase = AUDIO_RECORDER_STOPPING;
        }
    }
    else if (audio_recorder_callbacks.play != NULL)
    {
        ret = audio_recorder_callbacks.play(audio_recorder_callbacks.context, id);
        if (ret == 0)
        {
            audio_recorder_model.phase = AUDIO_RECORDER_LOADING;
            audio_recorder_model.playing_id = id;
        }
    }
    audio_recorder_action_error(ret);
    audio_recorder_refresh();
}

static void audio_recorder_delete_cancelled(lv_event_t *event)
{
    (void)event;
    audio_recorder_close_modal = true;
}

static void audio_recorder_delete_confirmed(lv_event_t *event)
{
    (void)event;
    if (audio_recorder_close_modal || !audio_recorder_input_available ||
        !audio_recorder_state_can_browse(&audio_recorder_model))
    {
        return;
    }
    int ret = audio_recorder_callbacks.delete_clip == NULL ? -ENOTSUP :
              audio_recorder_callbacks.delete_clip(audio_recorder_callbacks.context,
                                                    audio_recorder_delete_id);

    audio_recorder_close_modal = true;
    audio_recorder_model.error = ret;
    audio_recorder_model.phase = ret == 0 ? AUDIO_RECORDER_DELETING : AUDIO_RECORDER_DELETE_ERROR;
    if (ret == 0)
    {
        audio_recorder_model.playing_id = 0;
    }
    audio_recorder_refresh();
}

static void audio_recorder_delete_clicked(lv_event_t *event)
{
    unsigned int index = (unsigned int)(uintptr_t)lv_event_get_user_data(event);

    if (audio_recorder_delete_modal != NULL || index >= audio_recorder_model.count ||
        !audio_recorder_input_available || !audio_recorder_state_can_browse(&audio_recorder_model))
    {
        return;
    }
    /* Capture the stable clip ID, not a row index that can change on refresh. */
    audio_recorder_delete_id = audio_recorder_rows[index].id;
    audio_recorder_delete_modal = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(audio_recorder_delete_modal);
    lv_obj_set_size(audio_recorder_delete_modal, 360, 360);
    lv_obj_center(audio_recorder_delete_modal);
    lv_obj_set_style_bg_color(audio_recorder_delete_modal, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(audio_recorder_delete_modal, LV_OPA_70, 0);
    lv_obj_clear_flag(audio_recorder_delete_modal, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *card = lv_obj_create(audio_recorder_delete_modal);

    lv_obj_remove_style_all(card);
    lv_obj_set_size(card, 260, 178);
    lv_obj_center(card);
    lv_obj_set_style_radius(card, 18, 0);
    lv_obj_set_style_bg_color(card, lv_color_hex(0x203528), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    audio_recorder_label(card, "确定删除录音？", &audio_recorder_font_body, 23, 0xf5faf7);
    lv_obj_t *name = audio_recorder_label(card, "", &audio_recorder_font_body, 51, 0x9fe9c4);

    lv_label_set_text_fmt(name, "录音 %03u", (unsigned int)audio_recorder_delete_id);
    audio_recorder_label(card, "删除后无法恢复", &audio_recorder_font_body, 77, 0xa9beb2);
    for (unsigned int choice = 0; choice < 2; ++choice)
    {
        lv_obj_t *button = lv_btn_create(card);

        lv_obj_remove_style_all(button);
        lv_obj_set_size(button, 96, 36);
        lv_obj_set_pos(button, choice == 0 ? 19 : 145, 117);
        lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(button, lv_color_hex(choice == 0 ? 0x34513e : 0xffb3ab), 0);
        lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
        lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(button, choice == 0 ? audio_recorder_delete_cancelled :
                            audio_recorder_delete_confirmed, LV_EVENT_CLICKED, NULL);
        lv_obj_t *label = audio_recorder_label(button, choice == 0 ? "取消" : "确定",
            &audio_recorder_font_body, 0, choice == 0 ? 0xf5faf7 : 0x45150f);

        lv_obj_center(label);
    }
}

static lv_obj_t *audio_recorder_small_button(lv_obj_t *parent, const char *text,
                                            int y, lv_event_cb_t callback)
{
    lv_obj_t *button = lv_btn_create(parent);

    lv_obj_remove_style_all(button);
    lv_obj_set_size(button, 130, 28);
    lv_obj_align(button, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x263f31), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x1b2c22), LV_STATE_DISABLED);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = audio_recorder_label(button, text, &audio_recorder_font_body, 0, 0xaee8c7);

    lv_obj_center(label);
    return button;
}

static void audio_recorder_render_main(void)
{
    lv_obj_clean(audio_recorder_face);
    audio_recorder_history_visible = false;
    audio_recorder_label(audio_recorder_face, "录音机", &audio_recorder_font_title, 42, 0xf5faf7);
    lv_obj_t *row = lv_obj_create(audio_recorder_face);

    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 6, 0);
    lv_obj_align(row, LV_ALIGN_TOP_MID, 0, 85);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    audio_recorder_status_dot = lv_obj_create(row);
    lv_obj_remove_style_all(audio_recorder_status_dot);
    lv_obj_set_size(audio_recorder_status_dot, 6, 6);
    lv_obj_set_style_radius(audio_recorder_status_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(audio_recorder_status_dot, LV_OPA_COVER, 0);
    lv_obj_clear_flag(audio_recorder_status_dot, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    audio_recorder_status = audio_recorder_label(row, "待机", &audio_recorder_font_body, 0, 0xa9beb2);
    audio_recorder_label(audio_recorder_face, "剩余可录时长", &audio_recorder_font_body, 123, 0xc6dbd0);
    audio_recorder_time = audio_recorder_label(audio_recorder_face, "00:15", &audio_recorder_font_time,
                                              151, 0xf1faf5);
    audio_recorder_progress = lv_bar_create(audio_recorder_face);
    lv_obj_remove_style_all(audio_recorder_progress);
    lv_obj_set_size(audio_recorder_progress, 210, 8);
    lv_obj_align(audio_recorder_progress, LV_ALIGN_TOP_MID, 0, 203);
    lv_obj_set_style_bg_color(audio_recorder_progress, lv_color_hex(0x294336), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(audio_recorder_progress, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(audio_recorder_progress, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(audio_recorder_progress, lv_color_hex(0x7ce3b3), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(audio_recorder_progress, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(audio_recorder_progress, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    lv_bar_set_range(audio_recorder_progress, 0, AUDIO_RECORDER_RAM_BYTES);
    lv_obj_clear_flag(audio_recorder_progress, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    audio_recorder_diagnostic = audio_recorder_label(audio_recorder_face, "", LV_FONT_DEFAULT,
                                                     214, 0xffb3ab);
    audio_recorder_button = lv_btn_create(audio_recorder_face);
    lv_obj_remove_style_all(audio_recorder_button);
    lv_obj_set_size(audio_recorder_button, 156, 53);
    lv_obj_align(audio_recorder_button, LV_ALIGN_TOP_MID, 0, 234);
    lv_obj_set_style_bg_opa(audio_recorder_button, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(audio_recorder_button, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(audio_recorder_button, lv_color_hex(0x53675b), LV_STATE_DISABLED);
    lv_obj_add_event_cb(audio_recorder_button, audio_recorder_record_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_set_flex_flow(audio_recorder_button, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(audio_recorder_button, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(audio_recorder_button, 12, 0);
    lv_obj_clear_flag(audio_recorder_button, LV_OBJ_FLAG_SCROLLABLE);
    audio_recorder_button_icon = lv_obj_create(audio_recorder_button);
    lv_obj_remove_style_all(audio_recorder_button_icon);
    lv_obj_set_size(audio_recorder_button_icon, 12, 12);
    lv_obj_set_style_bg_opa(audio_recorder_button_icon, LV_OPA_COVER, 0);
    lv_obj_clear_flag(audio_recorder_button_icon, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    audio_recorder_button_text = audio_recorder_label(audio_recorder_button, "Start",
                                                     &audio_recorder_font_button, 0, 0x0c3825);
    audio_recorder_history_button = audio_recorder_small_button(audio_recorder_face, "历史录音", 303,
                                                               audio_recorder_history_clicked);
    audio_recorder_refresh();
}

static void audio_recorder_build_rows(void)
{
    lv_obj_clean(audio_recorder_history_list);
    memset(audio_recorder_rows, 0, sizeof(audio_recorder_rows));
    audio_recorder_rendered_generation = audio_recorder_model.history_generation;
    if (audio_recorder_model.count == 0U)
    {
        audio_recorder_label(audio_recorder_history_list, "暂无录音", &audio_recorder_font_body, 50, 0xa9beb2);
        return;
    }
    for (unsigned int i = 0; i < audio_recorder_model.count; ++i)
    {
        audio_recorder_rows[i].id = audio_recorder_model.clips[i].id;
        lv_obj_t *row = lv_obj_create(audio_recorder_history_list);

        audio_recorder_rows[i].row = row;
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_PCT(100), 58);
        lv_obj_set_style_bg_color(row, lv_color_hex(0x1c3024), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(row, 12, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x304a39), 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(row, audio_recorder_play_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        lv_obj_t *name = audio_recorder_label(row, "", &audio_recorder_font_body, 0, 0xf1faf5);

        lv_label_set_text_fmt(name, "录音 %03u", (unsigned int)audio_recorder_rows[i].id);
        lv_obj_align(name, LV_ALIGN_TOP_LEFT, 11, 7);
        lv_obj_t *duration = audio_recorder_label(row, "", &audio_recorder_font_body, 0, 0xa9beb2);
        uint32_t seconds = (audio_recorder_model.clips[i].duration_ms + 999U) / 1000U;

        lv_label_set_text_fmt(duration, "%02u:%02u", (unsigned int)(seconds / 60U),
                              (unsigned int)(seconds % 60U));
        lv_obj_align(duration, LV_ALIGN_TOP_LEFT, 11, 31);
        lv_obj_t *control = lv_btn_create(row);

        audio_recorder_rows[i].control = control;
        lv_obj_remove_style_all(control);
        lv_obj_set_size(control, 38, 38);
        lv_obj_align(control, LV_ALIGN_RIGHT_MID, -55, 0);
        lv_obj_set_style_bg_color(control, lv_color_hex(AUDIO_RECORDER_IDLE_BUTTON), 0);
        lv_obj_set_style_bg_opa(control, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(control, LV_RADIUS_CIRCLE, 0);
        lv_obj_clear_flag(control, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(control, audio_recorder_play_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        audio_recorder_rows[i].icon = audio_recorder_label(control, LV_SYMBOL_PLAY,
                                                          &lv_font_montserrat_14, 0, 0x103624);
        lv_obj_center(audio_recorder_rows[i].icon);
        lv_obj_t *trash = lv_btn_create(row);

        audio_recorder_rows[i].trash = trash;
        lv_obj_remove_style_all(trash);
        lv_obj_set_size(trash, 38, 38);
        lv_obj_align(trash, LV_ALIGN_RIGHT_MID, -9, 0);
        lv_obj_set_style_bg_color(trash, lv_color_hex(0x50342e), 0);
        lv_obj_set_style_bg_opa(trash, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(trash, LV_RADIUS_CIRCLE, 0);
        lv_obj_clear_flag(trash, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(trash, audio_recorder_delete_clicked, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        lv_obj_t *trash_icon = audio_recorder_label(trash, LV_SYMBOL_TRASH,
                                                    &lv_font_montserrat_14, 0, 0xffb3ab);

        lv_obj_center(trash_icon);
    }
}

static void audio_recorder_render_history(void)
{
    lv_obj_clean(audio_recorder_face);
    audio_recorder_history_visible = true;
    audio_recorder_label(audio_recorder_face, "历史录音", &audio_recorder_font_title, 35, 0xf5faf7);
    lv_obj_t *back = audio_recorder_small_button(audio_recorder_face, "返回", 76, audio_recorder_back_clicked);

    audio_recorder_history_back = back;
    lv_obj_set_size(back, 62, 26);
    lv_obj_align(back, LV_ALIGN_TOP_LEFT, 43, 76);
    lv_obj_t *count = audio_recorder_label(audio_recorder_face, "", &audio_recorder_font_body, 80, 0xa9beb2);

    lv_label_set_text_fmt(count, "共 %u 段", audio_recorder_model.count);
    audio_recorder_history_list = lv_obj_create(audio_recorder_face);
    lv_obj_remove_style_all(audio_recorder_history_list);
    lv_obj_set_size(audio_recorder_history_list, 270, 192);
    lv_obj_align(audio_recorder_history_list, LV_ALIGN_TOP_MID, 0, 111);
    lv_obj_set_style_pad_all(audio_recorder_history_list, 6, 0);
    lv_obj_set_style_pad_row(audio_recorder_history_list, 8, 0);
    lv_obj_set_flex_flow(audio_recorder_history_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(audio_recorder_history_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(audio_recorder_history_list, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_style_bg_color(audio_recorder_history_list, lv_color_hex(0x7ce3b3), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(audio_recorder_history_list, LV_OPA_70, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(audio_recorder_history_list, 2, LV_PART_SCROLLBAR);
    lv_obj_clear_flag(audio_recorder_history_list, LV_OBJ_FLAG_CLICKABLE);
    audio_recorder_history_note = audio_recorder_label(audio_recorder_face, "点击录音播放",
                                                       &audio_recorder_font_body, 313, 0xa9beb2);
    lv_obj_set_style_text_align(audio_recorder_history_note, LV_TEXT_ALIGN_CENTER, 0);
    audio_recorder_build_rows();
    audio_recorder_refresh();
}

static void audio_recorder_refresh(void)
{
    bool recording = audio_recorder_model.phase == AUDIO_RECORDER_RECORDING;
    uint32_t accent = recording ? AUDIO_RECORDER_ACTIVE_BUTTON : AUDIO_RECORDER_IDLE_BUTTON;

    if (audio_recorder_history_visible)
    {
        if (audio_recorder_rendered_generation != audio_recorder_model.history_generation)
        {
            audio_recorder_render_history();
            return;
        }
        for (unsigned int i = 0; i < audio_recorder_model.count; ++i)
        {
            bool enabled = audio_recorder_input_available &&
                           audio_recorder_state_can_browse(&audio_recorder_model);

            audio_recorder_enable(audio_recorder_rows[i].row, enabled);
            audio_recorder_enable(audio_recorder_rows[i].control, enabled);
            audio_recorder_enable(audio_recorder_rows[i].trash, enabled);
            bool active = audio_recorder_model.playing_id == audio_recorder_rows[i].id &&
                          audio_recorder_model.phase == AUDIO_RECORDER_PLAYING;
            bool loading = audio_recorder_model.playing_id == audio_recorder_rows[i].id &&
                           audio_recorder_model.phase == AUDIO_RECORDER_LOADING;

            if (active)
            {
                lv_obj_add_flag(audio_recorder_rows[i].icon, LV_OBJ_FLAG_HIDDEN);
            }
            else
            {
                lv_obj_clear_flag(audio_recorder_rows[i].icon, LV_OBJ_FLAG_HIDDEN);
                lv_label_set_text(audio_recorder_rows[i].icon, loading ? LV_SYMBOL_REFRESH : LV_SYMBOL_PLAY);
            }
            lv_obj_set_style_border_color(audio_recorder_rows[i].row,
                                          lv_color_hex(active ? 0x7ce3b3 : 0x304a39), 0);
            for (unsigned int bar = 0; bar < 3; ++bar)
            {
                lv_obj_t *wave = audio_recorder_rows[i].bars[bar];

                /* Only the playing row needs wave objects. Keeping 48 hidden
                 * bars for a full list leaves too little room for the modal. */
                if (active && wave == NULL)
                {
                    wave = lv_obj_create(audio_recorder_rows[i].control);
                    audio_recorder_rows[i].bars[bar] = wave;
                    lv_obj_remove_style_all(wave);
                    lv_obj_set_size(wave, 3, 8);
                    lv_obj_set_pos(wave, 11 + (int)bar * 6, 15);
                    lv_obj_set_style_bg_color(wave, lv_color_hex(0x103624), 0);
                    lv_obj_set_style_bg_opa(wave, LV_OPA_COVER, 0);
                    lv_obj_set_style_radius(wave, 1, 0);
                    lv_obj_clear_flag(wave, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
                }
                else if (!active && wave != NULL)
                {
                    lv_obj_del(wave);
                    audio_recorder_rows[i].bars[bar] = NULL;
                }
            }
        }
        audio_recorder_enable(audio_recorder_history_back, audio_recorder_input_available &&
                               audio_recorder_model.phase != AUDIO_RECORDER_DELETING);
        if (audio_recorder_model.phase == AUDIO_RECORDER_DELETING)
        {
            lv_label_set_text(audio_recorder_history_note, "删除中");
        }
        else if (audio_recorder_model.phase == AUDIO_RECORDER_DELETE_ERROR)
        {
            lv_label_set_text_fmt(audio_recorder_history_note, "删除失败 %d", audio_recorder_model.error);
        }
        else if (audio_recorder_model.error != 0)
        {
            lv_label_set_text_fmt(audio_recorder_history_note, "操作失败 %d", audio_recorder_model.error);
        }
        else
        {
            lv_label_set_text(audio_recorder_history_note,
                              audio_recorder_model.phase == AUDIO_RECORDER_PLAYING ? "再次点击停止" : "点击录音播放");
        }
        return;
    }
    uint32_t seconds = audio_recorder_state_seconds(&audio_recorder_model);
    uint32_t used = audio_recorder_model.recorded_bytes;

    if (audio_recorder_state_can_start(&audio_recorder_model))
    {
        used = 0;
    }
    if (used > AUDIO_RECORDER_RAM_BYTES)
    {
        used = AUDIO_RECORDER_RAM_BYTES;
    }
    lv_label_set_text_fmt(audio_recorder_time, "%02u:%02u", (unsigned int)(seconds / 60U),
                          (unsigned int)(seconds % 60U));
    lv_label_set_text(audio_recorder_status, audio_recorder_status_text());
    bool error = audio_recorder_model.phase == AUDIO_RECORDER_ERROR ||
                 audio_recorder_model.phase == AUDIO_RECORDER_SAVE_ERROR ||
                 audio_recorder_model.phase == AUDIO_RECORDER_DELETE_ERROR;

    lv_obj_set_style_text_color(audio_recorder_status, lv_color_hex(recording || error ? 0xffb3ab : 0xa9beb2), 0);
    lv_obj_set_style_bg_color(audio_recorder_status_dot, lv_color_hex(recording || error ? 0xffb3ab : 0xa9beb2), 0);
    const struct audio_recorder_flash_probe *probe = &audio_recorder_model.flash_probe;

    if (audio_recorder_model.phase == AUDIO_RECORDER_ERROR &&
        audio_recorder_model.storage_error_stage != AUDIO_RECORDER_STORAGE_NONE && probe->attempted)
    {
        if (probe->id_error != 0)
        {
            lv_label_set_text_fmt(audio_recorder_diagnostic, "SPI: %d", probe->id_error);
        }
        else if (probe->sfdp_error == 0)
        {
            lv_label_set_text_fmt(audio_recorder_diagnostic, "ID:%02X%02X%02X S:%02X%02X%02X%02X",
                probe->id[0], probe->id[1], probe->id[2], probe->sfdp_magic[0], probe->sfdp_magic[1],
                probe->sfdp_magic[2], probe->sfdp_magic[3]);
        }
        else
        {
            lv_label_set_text_fmt(audio_recorder_diagnostic, "ID:%02X%02X%02X", probe->id[0],
                                  probe->id[1], probe->id[2]);
        }
    }
    else
    {
        lv_label_set_text(audio_recorder_diagnostic, "");
    }
    lv_bar_set_value(audio_recorder_progress, AUDIO_RECORDER_RAM_BYTES - used, LV_ANIM_OFF);
    lv_label_set_text(audio_recorder_button_text, recording ? "Stop" :
                      audio_recorder_model.phase == AUDIO_RECORDER_SAVE_ERROR ? "Retry" : "Start");
    lv_obj_set_style_bg_color(audio_recorder_button, lv_color_hex(accent), 0);
    lv_obj_set_style_bg_color(audio_recorder_button,
                              lv_color_darken(lv_color_hex(accent), LV_OPA_20), LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(audio_recorder_button_icon, lv_color_hex(recording ? 0x45150f : 0x0c3825), 0);
    lv_obj_set_style_text_color(audio_recorder_button_text, lv_color_hex(recording ? 0x45150f : 0x0c3825), 0);
    lv_obj_set_style_radius(audio_recorder_button_icon, recording ? 2 : LV_RADIUS_CIRCLE, 0);
    audio_recorder_enable(audio_recorder_button, audio_recorder_input_available &&
                           (recording || audio_recorder_model.phase == AUDIO_RECORDER_SAVE_ERROR ||
                            audio_recorder_state_can_start(&audio_recorder_model)));
    audio_recorder_enable(audio_recorder_history_button, audio_recorder_input_available &&
                           audio_recorder_state_can_browse(&audio_recorder_model));
}

lv_obj_t *audio_recorder_ui_create(const struct audio_recorder_actions *actions)
{
    lv_obj_t *screen = lv_obj_create(NULL);

    memset(&audio_recorder_model, 0, sizeof(audio_recorder_model));
    memset(&audio_recorder_callbacks, 0, sizeof(audio_recorder_callbacks));
    if (actions != NULL)
    {
        audio_recorder_callbacks = *actions;
    }
    audio_recorder_input_available = true;
    audio_recorder_requested_view = -1;
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x1c1d21), 0);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_set_style_border_width(screen, 0, 0);
    lv_obj_add_event_cb(screen, audio_recorder_draw_background, LV_EVENT_DRAW_MAIN, NULL);
    audio_recorder_face = lv_obj_create(screen);
    lv_obj_remove_style_all(audio_recorder_face);
    lv_obj_set_size(audio_recorder_face, 354, 354);
    lv_obj_center(audio_recorder_face);
    lv_obj_set_style_radius(audio_recorder_face, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(audio_recorder_face, lv_color_hex(0x121d18), 0);
    lv_obj_set_style_bg_opa(audio_recorder_face, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(audio_recorder_face, 1, 0);
    lv_obj_set_style_border_color(audio_recorder_face, lv_color_hex(0x384f42), 0);
    lv_obj_set_style_clip_corner(audio_recorder_face, true, 0);
    lv_obj_clear_flag(audio_recorder_face, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    audio_recorder_render_main();
    return screen;
}

void audio_recorder_ui_update(const struct audio_recorder_state *state)
{
    audio_recorder_model = *state;
    audio_recorder_refresh();
}

void audio_recorder_ui_tick(uint32_t now)
{
    if (audio_recorder_close_modal && audio_recorder_delete_modal != NULL)
    {
        /* Close outside the input event, where deleting its ancestors is safe. */
        lv_obj_del(audio_recorder_delete_modal);
        audio_recorder_delete_modal = NULL;
        audio_recorder_delete_id = 0;
        audio_recorder_close_modal = false;
    }
    if (audio_recorder_requested_view >= 0)
    {
        bool history = audio_recorder_requested_view != 0;

        audio_recorder_requested_view = -1;
        if (history)
        {
            audio_recorder_render_history();
        }
        else
        {
            audio_recorder_render_main();
        }
    }
    if (!audio_recorder_history_visible || now - audio_recorder_last_animation < 80U)
    {
        return;
    }
    audio_recorder_last_animation = now;
    static const uint8_t heights[] = {5, 9, 16, 11, 20, 13, 7, 17};

    for (unsigned int i = 0; i < audio_recorder_model.count; ++i)
    {
        if (audio_recorder_model.phase != AUDIO_RECORDER_PLAYING ||
            audio_recorder_model.playing_id != audio_recorder_rows[i].id)
        {
            continue;
        }
        for (unsigned int bar = 0; bar < 3; ++bar)
        {
            uint8_t height = heights[(now / 80U + bar * 3U) % sizeof(heights)];

            lv_obj_set_size(audio_recorder_rows[i].bars[bar], 3, height);
            lv_obj_set_pos(audio_recorder_rows[i].bars[bar], 11 + (int)bar * 6, (38 - height) / 2);
        }
    }
}

void audio_recorder_ui_set_input_available(bool available)
{
    audio_recorder_input_available = available;
    audio_recorder_refresh();
}
