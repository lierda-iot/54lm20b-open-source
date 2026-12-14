#ifndef E_BADGE_ICONS_H
#define E_BADGE_ICONS_H
#include "lvgl.h"
enum e_badge_icon_id
{
    E_BADGE_ICON_ALBUM,
    E_BADGE_ICON_RECORDER,
    E_BADGE_ICON_GSENSOR,
    E_BADGE_ICON_GNSS,
    E_BADGE_ICON_SETTINGS,
    E_BADGE_ICON_AI_ROBOT,
    E_BADGE_ICON_EXPLORE,
    E_BADGE_ICON_MUSIC,
    E_BADGE_ICON_NAV_LEFT,
    E_BADGE_ICON_NAV_RIGHT,
    E_BADGE_ICON_MEDIA_PAUSE,
    E_BADGE_ICON_MEDIA_PLAY,
    E_BADGE_ICON_REC_DELETE,
    E_BADGE_ICON_REC_HISTORY,
    E_BADGE_ICON_REC_HOLD,
    E_BADGE_ICON_REC_WAVEFORM,
    E_BADGE_ICON_COUNT
};
extern const lv_img_dsc_t *const e_badge_icons_day[E_BADGE_ICON_COUNT];
extern const lv_img_dsc_t *const e_badge_icons_night[E_BADGE_ICON_COUNT];
#endif
