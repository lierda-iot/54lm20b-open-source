#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

void e_badge_display_register(void);
/** Audio owns the workspace until the service releases all retained PCM.
 * Switch only on the LVGL thread, before enqueuing audio work. */
void e_badge_display_set_audio_active(bool active);
uint8_t *e_badge_display_audio_buffer(void);
size_t e_badge_display_audio_buffer_size(void);
/* Only the album lease may use the full canvas including the PCM queue area. */
uint8_t *e_badge_display_album_buffer(void);
void e_badge_display_album_wait(bool wait);
uint32_t e_badge_display_refresh_count(void);
uint32_t e_badge_display_refresh_time_us(void);
