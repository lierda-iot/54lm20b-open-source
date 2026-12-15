#ifndef E_BADGE_AUDIO_H
#define E_BADGE_AUDIO_H
#include <stdbool.h>
#include <stdint.h>

/* Recorder requests run on the LVGL thread before queuing any PCM operation. */
int e_badge_audio_recorder_begin(void);
bool e_badge_audio_recorder_available(void);
void e_badge_audio_recorder_poll(bool retained);
/* Music worker waits for the LVGL thread to release the overlapping draw buffer. */
int e_badge_audio_music_acquire(void *context);
void e_badge_audio_music_release(void *context);
void e_badge_audio_poll(void);
#endif
