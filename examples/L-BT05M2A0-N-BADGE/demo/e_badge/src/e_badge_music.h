#ifndef E_BADGE_MUSIC_H
#define E_BADGE_MUSIC_H
#include "lvgl.h"
#include <stdbool.h>
#include <stdint.h>

/* Single UI instance, LVGL thread only. Back stops music before returning. */
lv_obj_t *e_badge_music_create(lv_obj_t *parent, void (*back)(void), uint32_t (*fault_count)(void));
void e_badge_music_set_theme(bool night);
void e_badge_music_open(void);
void e_badge_music_poll(uint32_t now);
void e_badge_music_init(void);
#endif
