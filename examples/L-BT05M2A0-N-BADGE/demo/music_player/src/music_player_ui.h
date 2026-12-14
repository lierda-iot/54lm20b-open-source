#ifndef MUSIC_PLAYER_UI_H
#define MUSIC_PLAYER_UI_H

#include "lvgl.h"

#include "music_player_service.h"
lv_obj_t *music_player_ui_create(void);
void music_player_ui_update(const struct music_player_state *state);

#endif
