#ifndef AUDIO_RECORDER_UI_H
#define AUDIO_RECORDER_UI_H

#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"
#include "audio_recorder_state.h"

struct audio_recorder_actions
{
    void *context;
    int (*start)(void *context);
    int (*stop)(void *context);
    int (*retry_save)(void *context);
    int (*play)(void *context, uint32_t id);
    int (*stop_play)(void *context);
    int (*pause_play)(void *context);
    int (*delete_clip)(void *context, uint32_t id);
    int (*reclaim_unknown)(void *context);
};

/* Single instance; LVGL thread only. Callbacks enqueue work and return quickly.
 * UI never captures audio, writes Flash, or invents recording/playback state.
 */
lv_obj_t *audio_recorder_ui_create(const struct audio_recorder_actions *actions);
void audio_recorder_ui_update(const struct audio_recorder_state *state);
void audio_recorder_ui_tick(uint32_t now);
void audio_recorder_ui_set_input_available(bool available);

#endif
