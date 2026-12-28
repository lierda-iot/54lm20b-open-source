#pragma once
#include "lvgl.h"

lv_obj_t *e_badge_gnss_create(lv_obj_t *parent, lv_event_cb_t input);
void e_badge_gnss_open(uint32_t now);
void e_badge_gnss_close(void);
void e_badge_gnss_set_theme(bool night);
void e_badge_gnss_poll(uint32_t now);
void e_badge_gnss_tap(lv_point_t point);
bool e_badge_gnss_back(void);
