#ifndef AUDIO_RECORDER_STATE_H
#define AUDIO_RECORDER_STATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "audio_recorder_diagnostics.h"

#define AUDIO_RECORDER_SECONDS 15U
#define AUDIO_RECORDER_RATE 8000U
#define AUDIO_RECORDER_BYTES_PER_SECOND (AUDIO_RECORDER_RATE * 2U)
/* PCM limit is independent of the bounded reusable recording buffer. */
#define AUDIO_RECORDER_PCM_BYTES (AUDIO_RECORDER_SECONDS * AUDIO_RECORDER_BYTES_PER_SECOND)
#define AUDIO_RECORDER_BUFFER_BYTES (AUDIO_RECORDER_BYTES_PER_SECOND * 1500U / 1000U)
#ifndef AUDIO_RECORDER_MAX_CLIPS
#define AUDIO_RECORDER_MAX_CLIPS 8U
#endif

enum audio_recorder_phase
{
    AUDIO_RECORDER_INITIALIZING,
    AUDIO_RECORDER_IDLE,
    AUDIO_RECORDER_STARTING,
    AUDIO_RECORDER_RECORDING,
    AUDIO_RECORDER_STOPPING,
    AUDIO_RECORDER_SAVING,
    AUDIO_RECORDER_LOADING,
    AUDIO_RECORDER_PLAYING,
    AUDIO_RECORDER_PAUSED,
    AUDIO_RECORDER_SAVE_ERROR,
    AUDIO_RECORDER_ERROR,
    AUDIO_RECORDER_DELETING,
    AUDIO_RECORDER_DELETE_ERROR,
};

enum audio_recorder_storage_stage
{
    AUDIO_RECORDER_STORAGE_NONE,
    AUDIO_RECORDER_STORAGE_DEVICE,
    AUDIO_RECORDER_STORAGE_PARTITION,
    AUDIO_RECORDER_STORAGE_IDENTITY,
    AUDIO_RECORDER_STORAGE_LAYOUT,
    AUDIO_RECORDER_STORAGE_HISTORY,
};

struct audio_recorder_clip
{
    uint32_t id;
    uint32_t duration_ms;
};

struct audio_recorder_flash_probe
{
    bool attempted;
    int id_error;
    int sfdp_error;
    uint8_t id[3];
    uint8_t sfdp_magic[4];
};

/* Worker publishes copies; LVGL consumes snapshots only. */
struct audio_recorder_state
{
    enum audio_recorder_phase phase;
    uint32_t recorded_bytes;
    uint32_t playing_id;
    uint32_t history_generation;
    int error;
    enum audio_recorder_storage_stage storage_error_stage;
    struct audio_recorder_flash_probe flash_probe;
    uint8_t count;
    uint8_t free_slots;
    bool ready;
    struct audio_recorder_audio_diagnostic audio;
    struct audio_recorder_clip clips[AUDIO_RECORDER_MAX_CLIPS]; /* Newest first. */
};

uint32_t audio_recorder_state_seconds(const struct audio_recorder_state *state);
bool audio_recorder_state_can_start(const struct audio_recorder_state *state);
bool audio_recorder_state_can_browse(const struct audio_recorder_state *state);

#endif
