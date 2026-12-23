#ifndef E_BADGE_AUDIO_H
#define E_BADGE_AUDIO_H
#include <stdbool.h>
#include <stdint.h>

/* Shared by music and recorded clips. Zero requests DAC mute. */
uint8_t e_badge_audio_volume(void);
void e_badge_audio_set_volume(uint8_t percent);

/* Recorder requests run on the LVGL thread before queuing any PCM operation. */
int e_badge_audio_recorder_begin(void);
bool e_badge_audio_recorder_available(void);
void e_badge_audio_recorder_poll(bool retained);
/* Music worker waits for the LVGL thread to release the overlapping draw buffer. */
int e_badge_audio_music_acquire(void *context);
void e_badge_audio_music_release(void *context);
/* Album shares the same workspace. begin is UI-only; acquire is worker-only.
 * Both release paths defer returning the workspace until the UI poll. */
int e_badge_audio_album_begin(void);
int e_badge_audio_album_acquire(void);
void e_badge_audio_album_release(void);
void e_badge_audio_poll(void);
#endif
