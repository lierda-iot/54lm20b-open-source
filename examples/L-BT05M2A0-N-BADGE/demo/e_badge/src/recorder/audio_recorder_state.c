#include "audio_recorder_state.h"

uint32_t audio_recorder_state_seconds(const struct audio_recorder_state *state)
{
    if (state->phase == AUDIO_RECORDER_IDLE || state->phase == AUDIO_RECORDER_STARTING ||
        state->phase == AUDIO_RECORDER_ERROR || state->phase == AUDIO_RECORDER_DELETE_ERROR)
    {
        return AUDIO_RECORDER_SECONDS;
    }
    uint32_t bytes = state->recorded_bytes;

    if (bytes >= AUDIO_RECORDER_PCM_BYTES)
    {
        return 0;
    }
    return (AUDIO_RECORDER_PCM_BYTES - bytes + AUDIO_RECORDER_BYTES_PER_SECOND - 1U) /
           AUDIO_RECORDER_BYTES_PER_SECOND;
}

bool audio_recorder_state_can_start(const struct audio_recorder_state *state)
{
    return state->ready && state->free_bytes > 0U && !state->storage_full &&
           (state->phase == AUDIO_RECORDER_IDLE || state->phase == AUDIO_RECORDER_ERROR ||
            state->phase == AUDIO_RECORDER_DELETE_ERROR || state->phase == AUDIO_RECORDER_CLEAN_ERROR);
}

bool audio_recorder_state_can_browse(const struct audio_recorder_state *state)
{
    return state->ready && (state->phase == AUDIO_RECORDER_IDLE ||
                            state->phase == AUDIO_RECORDER_ERROR ||
                            state->phase == AUDIO_RECORDER_DELETE_ERROR || state->phase == AUDIO_RECORDER_CLEAN_ERROR ||
                            state->phase == AUDIO_RECORDER_LOADING ||
                            state->phase == AUDIO_RECORDER_PLAYING ||
                            state->phase == AUDIO_RECORDER_PAUSED ||
                            (state->phase == AUDIO_RECORDER_STOPPING && state->playing_id != 0U));
}
