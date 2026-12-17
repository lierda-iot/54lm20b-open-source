#ifndef E_BADGE_ALBUM_H
#define E_BADGE_ALBUM_H
#include "lvgl.h"
lv_obj_t *e_badge_album_create(lv_obj_t *, void (*leave)(void), uint32_t (*fault_count)(void));
void e_badge_album_open(void);
void e_badge_album_set_theme(bool night);
void e_badge_album_poll(uint32_t now);
void e_badge_album_render_done(void);
#endif
