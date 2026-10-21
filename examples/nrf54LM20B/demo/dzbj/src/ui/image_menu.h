#ifndef IMAGE_MENU_H
#define IMAGE_MENU_H

#include "lvgl.h"

static inline bool image_menu_autoplay_enabled(void)
{
#if defined(CONFIG_APP_IMAGE_MENU_AUTOPLAY) && CONFIG_APP_IMAGE_MENU_AUTOPLAY
    return true;
#else
    return false;
#endif
}

/* Create once on the UI thread; parent and image resources must stay alive. */
void image_menu_create(lv_obj_t *parent, void (*on_home)(void));

#endif
