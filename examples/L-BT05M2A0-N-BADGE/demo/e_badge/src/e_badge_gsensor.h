#pragma once
#include "lvgl.h"

lv_obj_t *e_badge_gsensor_create(lv_obj_t *parent, void (*back)(void), uint32_t (*faults)(void));
void e_badge_gsensor_set_theme(bool night);
void e_badge_gsensor_open(void);
void e_badge_gsensor_close(void);
void e_badge_gsensor_poll(uint32_t now);
