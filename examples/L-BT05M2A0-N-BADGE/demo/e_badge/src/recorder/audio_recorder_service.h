#ifndef AUDIO_RECORDER_SERVICE_H
#define AUDIO_RECORDER_SERVICE_H

#include "audio_recorder_ui.h"

/* Starts background initialization. No audio/Flash I/O runs in UI callbacks. */
void audio_recorder_service_init(void);
void audio_recorder_service_idle_prepare(bool allowed);
/* UI thread only. Stop capture/playback and drain Flash operations. A
 * recoverable save failure leaves the worker running for Retry. */
int audio_recorder_service_shutdown(void);
int audio_recorder_service_init_with_buffer(void *buffer, size_t bytes);
void audio_recorder_service_snapshot(struct audio_recorder_state *state);
const struct audio_recorder_actions *audio_recorder_service_actions(void);

#endif
