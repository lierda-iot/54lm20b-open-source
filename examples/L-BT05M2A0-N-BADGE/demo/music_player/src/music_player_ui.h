#ifndef MUSIC_PLAYER_UI_H
#define MUSIC_PLAYER_UI_H

#include "lvgl.h"

/* Static reference layout. No playback, file access, input or timer callbacks. */
lv_obj_t *music_player_ui_create(void);

#endif
