#include "e_badge_recorder.h"
#include "e_badge_display.h"
#include "e_badge_audio.h"
#include "e_badge_icons.h"
#include "audio_recorder_service.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

LV_FONT_DECLARE(e_badge_font_recorder);
#define REC_VISIBLE_ROWS 5U
#define REC_ROW_PITCH 68U

/* Match the v3 wireframe: small top caption, waveform, microphone/history,
 * outlined history cards, and a pink bottom return gesture/button. */
enum e_badge_recorder_action
{
    REC_BACK,
    REC_HISTORY,
    REC_PLAY,
    REC_DELETE,
    REC_CONFIRM,
    REC_CANCEL,
    REC_CLEAN,
};
struct e_badge_recorder_row
{
    lv_obj_t *card, *text, *play, *remove;
    uint32_t id;
};
static struct
{
    lv_obj_t *root, *record, *history, *list, *extent, *caption, *history_caption;
    lv_obj_t *mic, *mic_image, *wave, *history_icon, *hint, *status, *empty, *cleanup;
    lv_obj_t *back_image, *home, *modal, *dialog, *question, *confirm, *cancel;
    lv_obj_t *confirm_text, *cancel_text, *rim;
    struct e_badge_recorder_row rows[REC_VISIBLE_ROWS];
    struct audio_recorder_state state;
    void (*back)(void);
    uint32_t (*fault_count)(void);
    uint32_t press_faults, hold_faults, pending_delete, tick;
    bool night, history_open, recording_requested, have_state, audio_available, pending_cleanup;
} e_badge_recorder;

static uint32_t e_badge_recorder_faults(void)
{
    return e_badge_recorder.fault_count ? e_badge_recorder.fault_count() : 0;
}
static const lv_img_dsc_t *e_badge_recorder_icon(enum e_badge_icon_id id)
{
    return (e_badge_recorder.night ? e_badge_icons_night : e_badge_icons_day)[id];
}
static lv_color_t e_badge_recorder_ink(void)
{
    return lv_color_hex(e_badge_recorder.night ? 0xf5f3ff : 0x161823);
}
static lv_color_t e_badge_recorder_bg(void)
{
    return lv_color_hex(e_badge_recorder.night ? 0x090617 : 0xfffdf8);
}
static lv_color_t e_badge_recorder_card(void)
{
    return lv_color_hex(e_badge_recorder.night ? 0x15102b : 0xffffff);
}
static lv_obj_t *e_badge_recorder_box(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}
static void e_badge_recorder_set_text(lv_obj_t *label, const char *text)
{
    if (strcmp(lv_label_get_text(label), text) != 0)
        lv_label_set_text(label, text);
}
static lv_obj_t *e_badge_recorder_label(lv_obj_t *parent, const char *text, int x, int y, int width)
{
    lv_obj_t *obj = lv_label_create(parent);
    lv_obj_set_style_text_font(obj, &e_badge_font_recorder, 0);
    lv_obj_set_style_text_color(obj, e_badge_recorder_ink(), 0);
    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_width(obj, width);
    e_badge_recorder_set_text(obj, text);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}
static lv_obj_t *e_badge_recorder_image(lv_obj_t *parent, enum e_badge_icon_id id)
{
    lv_obj_t *obj = lv_img_create(parent);
    lv_img_set_src(obj, e_badge_recorder_icon(id));
    lv_obj_center(obj);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}
static bool e_badge_recorder_playing(void)
{
    enum audio_recorder_phase phase = e_badge_recorder.state.phase;
    return phase == AUDIO_RECORDER_LOADING || phase == AUDIO_RECORDER_PLAYING ||
           phase == AUDIO_RECORDER_PAUSED ||
           (phase == AUDIO_RECORDER_STOPPING && e_badge_recorder.state.playing_id != 0);
}
static void e_badge_recorder_refresh(void);

/* The large LVGL buffer aliases PCM. Release it synchronously on the UI
 * thread BEFORE a worker can begin writing audio. SAVE_ERROR protects the unsaved ring tail. */
static int e_badge_recorder_start(void)
{
    const struct audio_recorder_actions *actions = audio_recorder_service_actions();
    int ret = e_badge_audio_recorder_begin();
    return ret ? ret : actions->start(actions->context);
}
static void e_badge_recorder_release(void)
{
    if (!e_badge_recorder.recording_requested)
        return;
    const struct audio_recorder_actions *actions = audio_recorder_service_actions();
    e_badge_recorder.recording_requested = false;
    (void)actions->stop(actions->context);
    lv_obj_set_style_border_width(e_badge_recorder.mic, 0, 0);
}
static void e_badge_recorder_mic_event(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    const struct audio_recorder_actions *actions = audio_recorder_service_actions();
    if (code == LV_EVENT_PRESSED) {
        e_badge_recorder.hold_faults = e_badge_recorder_faults();
        return;
    }
    if (code != LV_EVENT_CLICKED || e_badge_recorder.hold_faults != e_badge_recorder_faults()) return;
    enum audio_recorder_phase phase = e_badge_recorder.state.phase;
    if (e_badge_recorder.recording_requested || phase == AUDIO_RECORDER_RECORDING || phase == AUDIO_RECORDER_STARTING) {
        e_badge_recorder.recording_requested = true;
        e_badge_recorder_release();
    } else if (phase == AUDIO_RECORDER_SAVE_ERROR) {
        if (!e_badge_audio_recorder_begin()) (void)actions->retry_save(actions->context);
    } else if (audio_recorder_state_can_start(&e_badge_recorder.state)) {
        e_badge_recorder.recording_requested = e_badge_recorder_start() == 0;
        if (e_badge_recorder.recording_requested) lv_obj_set_style_border_width(e_badge_recorder.mic, 2, 0);
    }
}
static void e_badge_recorder_show_history(bool show)
{
    e_badge_recorder.history_open = show;
    lv_obj_add_flag(show ? e_badge_recorder.record : e_badge_recorder.history, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(show ? e_badge_recorder.history : e_badge_recorder.record, LV_OBJ_FLAG_HIDDEN);
    e_badge_recorder_refresh();
}
static void e_badge_recorder_close_modal(void)
{
    e_badge_recorder.pending_delete = 0;
    e_badge_recorder.pending_cleanup = false;
    lv_obj_add_flag(e_badge_recorder.modal, LV_OBJ_FLAG_HIDDEN);
}
static void e_badge_recorder_click(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_PRESSED)
    {
        e_badge_recorder.press_faults = e_badge_recorder_faults();
        return;
    }
    if (code != LV_EVENT_CLICKED || e_badge_recorder.press_faults != e_badge_recorder_faults())
        return;
    enum e_badge_recorder_action action = (uintptr_t)lv_event_get_user_data(event);
    const struct audio_recorder_actions *actions = audio_recorder_service_actions();
    lv_obj_t *target = lv_event_get_target(event);
    if (action == REC_CANCEL)
    {
        e_badge_recorder_close_modal();
    }
    else if (action == REC_CONFIRM)
    {
        uint32_t id = e_badge_recorder.pending_delete;
        bool cleanup = e_badge_recorder.pending_cleanup;
        e_badge_recorder_close_modal();
        if (cleanup) {
            if (!e_badge_audio_recorder_begin()) (void)actions->reclaim_unknown(actions->context);
        } else if (id != 0)
            (void)actions->delete_clip(actions->context, id);
    }
    else if (action == REC_CLEAN)
    {
        if (e_badge_recorder.history_open && e_badge_recorder.audio_available &&
            audio_recorder_state_can_browse(&e_badge_recorder.state) && e_badge_recorder.state.protected_bytes) {
            e_badge_recorder.pending_delete = 0;
            e_badge_recorder.pending_cleanup = true;
            e_badge_recorder_set_text(e_badge_recorder.question, "清理保留空间？\n未识别旧数据将删除\n保留有效录音和音乐");
            lv_obj_clear_flag(e_badge_recorder.modal, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(e_badge_recorder.modal);
        }
    }
    else if (action == REC_BACK)
    {
        if (e_badge_recorder.history_open)
        {
            (void)actions->stop_play(actions->context);
            e_badge_recorder_show_history(false);
        }
        else
        {
            e_badge_recorder_release();
            if (e_badge_recorder.back)
                e_badge_recorder.back();
        }
    }
    else if (action == REC_HISTORY)
    {
        if (audio_recorder_state_can_browse(&e_badge_recorder.state))
            e_badge_recorder_show_history(true);
    }
    else
    {
        for (unsigned i = 0; i < REC_VISIBLE_ROWS; ++i)
        {
            struct e_badge_recorder_row *row = &e_badge_recorder.rows[i];
            if (target != row->card && target != row->play && target != row->remove)
                continue;
            if (!audio_recorder_state_can_browse(&e_badge_recorder.state) || row->id == 0)
                break;
            if (action == REC_DELETE)
            {
                char text[80];
                e_badge_recorder.pending_delete = row->id;
                snprintf(text, sizeof(text), "确定删除\n录音%02u？", (unsigned)row->id);
                e_badge_recorder_set_text(e_badge_recorder.question, text);
                lv_obj_clear_flag(e_badge_recorder.modal, LV_OBJ_FLAG_HIDDEN);
                lv_obj_move_foreground(e_badge_recorder.modal);
            }
            else if (e_badge_recorder.state.playing_id == row->id && e_badge_recorder_playing())
            {
                (void)actions->pause_play(actions->context);
            }
            else
            {
                if (!e_badge_audio_recorder_begin()) (void)actions->play(actions->context, row->id);
            }
            break;
        }
    }
}
static lv_obj_t *e_badge_recorder_button(lv_obj_t *parent, int x, int y, int w, int h,
                                         enum e_badge_recorder_action action)
{
    lv_obj_t *obj = e_badge_recorder_box(parent, x, y, w, h);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj, e_badge_recorder_click, LV_EVENT_ALL, (void *)(uintptr_t)action);
    return obj;
}
/* Virtualize history: at most five reusable cards cover the viewport, even
 * when history spans all available storage blocks. Scrolling never allocates new widgets. */
static void e_badge_recorder_rows_refresh(void)
{
    int scroll = lv_obj_get_scroll_y(e_badge_recorder.list);
    unsigned first = scroll > 0 ? (unsigned)scroll / REC_ROW_PITCH : 0U;
    if (first > 0U)
        --first;
    for (unsigned i = 0; i < REC_VISIBLE_ROWS; ++i)
    {
        struct e_badge_recorder_row *row = &e_badge_recorder.rows[i];
        unsigned index = first + i;
        bool visible = index < e_badge_recorder.state.count;
        if (!visible)
        {
            row->id = 0;
            if (row->card)
                lv_obj_add_flag(row->card, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        if (!row->card)
        {
            row->card = e_badge_recorder_button(e_badge_recorder.list, 2, (int)index * REC_ROW_PITCH, 276, 56,
                                                REC_PLAY);
            lv_obj_set_style_radius(row->card, 15, 0);
            lv_obj_set_style_border_width(row->card, 1, 0);
            lv_obj_set_style_bg_opa(row->card, LV_OPA_COVER, 0);
            row->play = e_badge_recorder_button(row->card, 0, 4, 48, 48, REC_PLAY);
            e_badge_recorder_image(row->play, E_BADGE_ICON_MEDIA_PLAY);
            row->text = e_badge_recorder_label(row->card, "", 50, 18, 174);
            row->remove = e_badge_recorder_button(row->card, 228, 4, 48, 48, REC_DELETE);
            e_badge_recorder_image(row->remove, E_BADGE_ICON_REC_DELETE);
        }
        lv_obj_set_y(row->card, (int)index * REC_ROW_PITCH);
        row->id = e_badge_recorder.state.clips[index].id;
        lv_obj_clear_flag(row->card, LV_OBJ_FLAG_HIDDEN);
        unsigned seconds = (e_badge_recorder.state.clips[index].duration_ms + 999U) / 1000U;
        char text[64];
        snprintf(text, sizeof(text), "录音%02u · %02u:%02u", (unsigned)row->id, seconds / 60U, seconds % 60U);
        e_badge_recorder_set_text(row->text, text);
        lv_obj_set_style_bg_color(row->card, e_badge_recorder_card(), 0);
        lv_obj_set_style_border_color(row->card, e_badge_recorder_ink(), 0);
        lv_obj_set_style_text_color(row->text, e_badge_recorder_ink(), 0);
        lv_img_set_src(lv_obj_get_child(row->remove, 0), e_badge_recorder_icon(E_BADGE_ICON_REC_DELETE));
    }
    if (e_badge_recorder.state.count)
        lv_obj_add_flag(e_badge_recorder.empty, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_clear_flag(e_badge_recorder.empty, LV_OBJ_FLAG_HIDDEN);
}
static void e_badge_recorder_build_rows(void)
{
    unsigned count = e_badge_recorder.state.count;
    lv_obj_set_height(e_badge_recorder.extent, count ? count * REC_ROW_PITCH - 12U : 1U);
    lv_obj_scroll_to_y(e_badge_recorder.list, 0, LV_ANIM_OFF);
    e_badge_recorder_rows_refresh();
}
static void e_badge_recorder_scroll(lv_event_t *event)
{
    (void)event;
    e_badge_recorder_rows_refresh();
    e_badge_recorder_refresh();
}
static void e_badge_recorder_refresh(void)
{
    char text[100];
    const struct audio_recorder_state *state = &e_badge_recorder.state;
    unsigned elapsed = state->recorded_bytes / AUDIO_RECORDER_BYTES_PER_SECOND;
    snprintf(text, sizeof(text), "录音 · %02u:%02u", elapsed / 60U, elapsed % 60U);
    e_badge_recorder_set_text(e_badge_recorder.caption, text);
    snprintf(text, sizeof(text), "历史录音 · %u 条", state->count);
    e_badge_recorder_set_text(e_badge_recorder.history_caption, text);
    const char *status = e_badge_recorder.history_open ? "点击播放 · 再次点击暂停" : "单次最多1分钟";
    if (!e_badge_recorder.have_state || state->phase == AUDIO_RECORDER_INITIALIZING)
        status = "初始化中";
    else if (state->phase == AUDIO_RECORDER_STARTING)
        status = "准备中";
    else if (state->phase == AUDIO_RECORDER_RECORDING)
        status = "再次点击停止 · 最多1分钟";
    else if (state->phase == AUDIO_RECORDER_STOPPING)
        status = state->playing_id ? "停止播放" : "保存中";
    else if (state->phase == AUDIO_RECORDER_SAVING)
        status = "保存中";
    else if (state->phase == AUDIO_RECORDER_SAVE_ERROR)
        status = "保存失败 · 点击重试";
    else if (!state->ready)
        status = state->storage_error_stage != AUDIO_RECORDER_STORAGE_NONE ? "闪存未就绪" : "录音未就绪";
    else if (state->phase == AUDIO_RECORDER_DELETE_ERROR)
        status = "删除失败";
    else if (state->phase == AUDIO_RECORDER_ERROR)
        status = "操作失败";
    else if (state->phase == AUDIO_RECORDER_LOADING)
        status = "加载中";
    else if (state->phase == AUDIO_RECORDER_PLAYING)
        status = "播放中";
    else if (state->phase == AUDIO_RECORDER_PAUSED)
        status = "已暂停";
    else if (state->phase == AUDIO_RECORDER_DELETING)
        status = "删除中";
    else if (state->phase == AUDIO_RECORDER_CLEANING)
        status = "清理中";
    else if (state->phase == AUDIO_RECORDER_CLEAN_ERROR)
        status = "清理失败";
    else if (!e_badge_recorder.audio_available)
        status = "音频忙，请稍候";
    else if (state->storage_full)
        status = "录音已满 · 请删除历史";
    else if (state->storage_low && state->phase != AUDIO_RECORDER_DELETING)
        status = "录音即将存满";
    /* Capacity warnings stay visible while capture/playback continues. */
    if (state->ready && !state->error && state->storage_low &&
        (state->phase == AUDIO_RECORDER_RECORDING || state->phase == AUDIO_RECORDER_IDLE))
        status = state->storage_full ? "录音已满 · 请删除历史" : "录音即将存满";
    lv_obj_set_style_text_color(e_badge_recorder.status,
        state->storage_low ? lv_color_hex(0xff4d8d) : e_badge_recorder_ink(), 0);
    e_badge_recorder_set_text(e_badge_recorder.hint,
        state->phase == AUDIO_RECORDER_RECORDING ? "再次点击麦克风停止" : "点击录音 · 右侧查看历史");
    if (e_badge_recorder.history_open && state->protected_bytes)
        lv_obj_clear_flag(e_badge_recorder.cleanup, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(e_badge_recorder.cleanup, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_color(e_badge_recorder.cleanup, lv_color_hex(0xff4d8d), 0);
    if (state->protected_bytes && state->phase == AUDIO_RECORDER_IDLE) {
        if (state->storage_full)
            status = e_badge_recorder.history_open ? "录音已满 · 可清理旧数据" : "录音已满 · 历史页清理";
        else if (e_badge_recorder.history_open && !state->storage_low)
            status = "点击上方清理旧数据";
    }
    if (!e_badge_recorder.history_open && state->ready && state->phase == AUDIO_RECORDER_IDLE &&
        state->capture_warning && !state->storage_full) {
        status = "录音中断 · 已保存";
        lv_obj_set_style_text_color(e_badge_recorder.status, lv_color_hex(0xff4d8d), 0);
    }
    if (state->error)
    {
        snprintf(text, sizeof(text), "%s (%d)", status, state->error);
        e_badge_recorder_set_text(e_badge_recorder.status, text);
    }
    else
        e_badge_recorder_set_text(e_badge_recorder.status, status);
    for (unsigned i = 0; i < REC_VISIBLE_ROWS; ++i)
    {
        struct e_badge_recorder_row *row = &e_badge_recorder.rows[i];
        if (!row->card || !row->id)
            continue;
        bool playing = state->playing_id == row->id &&
                       (state->phase == AUDIO_RECORDER_PLAYING || state->phase == AUDIO_RECORDER_LOADING);
        lv_img_set_src(lv_obj_get_child(row->play, 0),
                       e_badge_recorder_icon(playing ? E_BADGE_ICON_MEDIA_PAUSE : E_BADGE_ICON_MEDIA_PLAY));
        lv_obj_set_style_border_color(row->card, playing ? lv_color_hex(0xff4d8d) : e_badge_recorder_ink(),
                                      0);
    }
}
void e_badge_recorder_set_theme(bool night)
{
    if (!e_badge_recorder.root)
        return;
    e_badge_recorder.night = night;
    lv_obj_set_style_bg_color(e_badge_recorder.root, e_badge_recorder_bg(), 0);
    lv_obj_set_style_border_color(e_badge_recorder.rim, lv_color_hex(night ? 0x25203c : 0xe8e3d8), 0);
    lv_obj_t *labels[] = {e_badge_recorder.caption,    e_badge_recorder.history_caption,
                          e_badge_recorder.hint,       e_badge_recorder.status,
                          e_badge_recorder.empty,      e_badge_recorder.cleanup, e_badge_recorder.question,
                          e_badge_recorder.cancel_text};
    for (unsigned i = 0; i < sizeof(labels) / sizeof(labels[0]); ++i)
        lv_obj_set_style_text_color(labels[i], e_badge_recorder_ink(), 0);
    lv_img_set_src(e_badge_recorder.back_image, e_badge_recorder_icon(E_BADGE_ICON_NAV_LEFT));
    lv_img_set_src(e_badge_recorder.wave, e_badge_recorder_icon(E_BADGE_ICON_REC_WAVEFORM));
    lv_img_set_src(e_badge_recorder.mic_image, e_badge_recorder_icon(E_BADGE_ICON_REC_HOLD));
    lv_img_set_src(e_badge_recorder.history_icon, e_badge_recorder_icon(E_BADGE_ICON_REC_HISTORY));
    lv_obj_set_style_bg_color(e_badge_recorder.dialog, e_badge_recorder_bg(), 0);
    lv_obj_set_style_bg_color(e_badge_recorder.cancel, e_badge_recorder_card(), 0);
    lv_obj_set_style_border_color(e_badge_recorder.cancel, e_badge_recorder_ink(), 0);
    e_badge_recorder_build_rows();
    e_badge_recorder_refresh();
}
void e_badge_recorder_open(void)
{
    e_badge_recorder_close_modal();
    e_badge_recorder_show_history(false);
}
int e_badge_recorder_init(void)
{
    return audio_recorder_service_init_with_buffer(e_badge_display_audio_buffer(), e_badge_display_audio_buffer_size());
}
void e_badge_recorder_poll(uint32_t now)
{
    struct audio_recorder_state state;
    audio_recorder_service_snapshot(&state);
    /* A worker publishes these phases only after joining the Flash writer and
     * closing audio. Never release the ring after stop() alone or on SAVE_ERROR. */
    bool retained = state.phase != AUDIO_RECORDER_IDLE && state.phase != AUDIO_RECORDER_ERROR &&
                    state.phase != AUDIO_RECORDER_DELETE_ERROR && state.phase != AUDIO_RECORDER_CLEAN_ERROR &&
                    state.phase != AUDIO_RECORDER_INITIALIZING;
    e_badge_audio_recorder_poll(retained);
    const struct audio_recorder_state *previous = &e_badge_recorder.state;
    bool history_changed =
        !e_badge_recorder.have_state || state.history_generation != previous->history_generation;
    bool available = e_badge_audio_recorder_available();
    bool changed = available != e_badge_recorder.audio_available || !e_badge_recorder.have_state || history_changed || state.phase != previous->phase ||
                   state.error != previous->error || state.capture_warning != previous->capture_warning ||
                   state.ready != previous->ready ||
                   state.count != previous->count || state.storage_low != previous->storage_low ||
                   state.storage_full != previous->storage_full ||
                   state.protected_bytes != previous->protected_bytes ||
                   state.playing_id != previous->playing_id ||
                   state.recorded_bytes / AUDIO_RECORDER_BYTES_PER_SECOND !=
                       previous->recorded_bytes / AUDIO_RECORDER_BYTES_PER_SECOND;
    e_badge_recorder.audio_available = available;
    e_badge_recorder.state = state;
    e_badge_recorder.have_state = true;
    if (history_changed)
        e_badge_recorder_build_rows();
    if (changed)
        e_badge_recorder_refresh();
    if (e_badge_recorder.recording_requested &&
        (state.phase == AUDIO_RECORDER_IDLE || state.phase == AUDIO_RECORDER_SAVE_ERROR ||
         state.phase == AUDIO_RECORDER_ERROR || e_badge_recorder.hold_faults != e_badge_recorder_faults()))
        e_badge_recorder_release();
    bool visible = !lv_obj_has_flag(e_badge_recorder.root, LV_OBJ_FLAG_HIDDEN);
    if (visible && !e_badge_recorder.history_open && (uint32_t)(now - e_badge_recorder.tick) >= 120U)
    {
        e_badge_recorder.tick = now;
        bool recording = state.phase == AUDIO_RECORDER_RECORDING;
        lv_obj_set_style_opa(e_badge_recorder.wave, recording && (now / 240U) % 2U ? LV_OPA_60 : LV_OPA_COVER,
                             0);
    }
}
lv_obj_t *e_badge_recorder_create(lv_obj_t *parent, void (*back)(void), uint32_t (*fault_count)(void))
{
    if (e_badge_recorder.root)
        return e_badge_recorder.root;
    e_badge_recorder.back = back;
    e_badge_recorder.fault_count = fault_count;
    e_badge_recorder.root = e_badge_recorder_box(parent, 0, 0, 360, 360);
    lv_obj_set_style_bg_opa(e_badge_recorder.root, LV_OPA_COVER, 0);
    lv_obj_add_flag(e_badge_recorder.root, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    e_badge_recorder.rim = e_badge_recorder_box(e_badge_recorder.root, 4, 4, 352, 352);
    lv_obj_set_style_radius(e_badge_recorder.rim, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(e_badge_recorder.rim, 1, 0);
    e_badge_recorder.record = e_badge_recorder_box(e_badge_recorder.root, 0, 0, 360, 360);
    e_badge_recorder.history = e_badge_recorder_box(e_badge_recorder.root, 0, 0, 360, 360);
    lv_obj_add_flag(e_badge_recorder.history, LV_OBJ_FLAG_HIDDEN);
    e_badge_recorder.caption = e_badge_recorder_label(e_badge_recorder.record, "录音 · 00:00", 98, 54, 190);
    e_badge_recorder.history_caption =
        e_badge_recorder_label(e_badge_recorder.history, "历史录音 · 0 条", 98, 54, 190);
    e_badge_recorder.wave = e_badge_recorder_image(e_badge_recorder.record, E_BADGE_ICON_REC_WAVEFORM);
    lv_obj_set_align(e_badge_recorder.wave, LV_ALIGN_TOP_LEFT);
    lv_obj_set_pos(e_badge_recorder.wave, 156, 122);
    e_badge_recorder.mic = e_badge_recorder_box(e_badge_recorder.record, 101, 195, 72, 72);
    lv_obj_add_flag(e_badge_recorder.mic, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_color(e_badge_recorder.mic, lv_color_hex(0xff4d8d), 0);
    lv_obj_set_style_radius(e_badge_recorder.mic, LV_RADIUS_CIRCLE, 0);
    lv_obj_add_event_cb(e_badge_recorder.mic, e_badge_recorder_mic_event, LV_EVENT_ALL, NULL);
    e_badge_recorder.mic_image = e_badge_recorder_image(e_badge_recorder.mic, E_BADGE_ICON_REC_HOLD);
    lv_obj_t *history = e_badge_recorder_button(e_badge_recorder.record, 187, 195, 72, 72, REC_HISTORY);
    e_badge_recorder.history_icon = e_badge_recorder_image(history, E_BADGE_ICON_REC_HISTORY);
    e_badge_recorder.hint =
        e_badge_recorder_label(e_badge_recorder.record, "点击录音 · 右侧查看历史", 52, 271, 256);
    e_badge_recorder.list = e_badge_recorder_box(e_badge_recorder.history, 40, 111, 280, 160);
    lv_obj_add_flag(e_badge_recorder.list, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_scroll_dir(e_badge_recorder.list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(e_badge_recorder.list, LV_SCROLLBAR_MODE_OFF);
    lv_obj_clear_flag(e_badge_recorder.list, LV_OBJ_FLAG_SCROLL_ELASTIC);
    e_badge_recorder.extent = e_badge_recorder_box(e_badge_recorder.list, 0, 0, 1, 1);
    lv_obj_add_event_cb(e_badge_recorder.list, e_badge_recorder_scroll, LV_EVENT_SCROLL, NULL);
    e_badge_recorder.empty = e_badge_recorder_label(e_badge_recorder.history, "暂无录音", 80, 174, 200);
    e_badge_recorder.status = e_badge_recorder_label(e_badge_recorder.root, "初始化中", 48, 294, 264);
    e_badge_recorder.cleanup = e_badge_recorder_label(e_badge_recorder.root, "清理旧数据", 48, 84, 264);
    lv_obj_add_flag(e_badge_recorder.cleanup, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(e_badge_recorder.cleanup, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(e_badge_recorder.cleanup, e_badge_recorder_click, LV_EVENT_ALL, (void *)(uintptr_t)REC_CLEAN);
    lv_obj_t *back_button = e_badge_recorder_button(e_badge_recorder.root, 44, 44, 48, 48, REC_BACK);
    e_badge_recorder.back_image = e_badge_recorder_image(back_button, E_BADGE_ICON_NAV_LEFT);
    e_badge_recorder.home = e_badge_recorder_button(e_badge_recorder.root, 132, 322, 96, 30, REC_BACK);
    lv_obj_t *bar = e_badge_recorder_box(e_badge_recorder.home, 14, 10, 68, 6);
    lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0xff4d8d), 0);
    e_badge_recorder.modal = e_badge_recorder_box(e_badge_recorder.root, 0, 0, 360, 360);
    lv_obj_add_flag(e_badge_recorder.modal, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(e_badge_recorder.modal, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(e_badge_recorder.modal, LV_OPA_50, 0);
    e_badge_recorder.dialog = e_badge_recorder_box(e_badge_recorder.modal, 60, 98, 240, 168);
    lv_obj_set_style_bg_opa(e_badge_recorder.dialog, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(e_badge_recorder.dialog, 20, 0);
    lv_obj_set_style_border_width(e_badge_recorder.dialog, 2, 0);
    lv_obj_set_style_border_color(e_badge_recorder.dialog, lv_color_hex(0xff4d8d), 0);
    e_badge_recorder.question = e_badge_recorder_label(e_badge_recorder.dialog, "", 14, 18, 212);
    e_badge_recorder.cancel = e_badge_recorder_button(e_badge_recorder.dialog, 16, 112, 96, 40, REC_CANCEL);
    e_badge_recorder.confirm = e_badge_recorder_button(e_badge_recorder.dialog, 128, 112, 96, 40, REC_CONFIRM);
    lv_obj_t *buttons[] = {e_badge_recorder.cancel, e_badge_recorder.confirm};
    for (unsigned i = 0; i < 2; ++i)
    {
        lv_obj_set_style_radius(buttons[i], 12, 0);
        lv_obj_set_style_bg_opa(buttons[i], LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(buttons[i], i == 0 ? 1 : 0, 0);
    }
    lv_obj_set_style_bg_color(e_badge_recorder.confirm, lv_color_hex(0xff4d8d), 0);
    e_badge_recorder.cancel_text = e_badge_recorder_label(e_badge_recorder.cancel, "取消", 0, 10, 96);
    e_badge_recorder.confirm_text = e_badge_recorder_label(e_badge_recorder.confirm, "确定", 0, 10, 96);
    lv_obj_set_style_text_color(e_badge_recorder.confirm_text, lv_color_white(), 0);
    e_badge_recorder_set_theme(false);
    return e_badge_recorder.root;
}
