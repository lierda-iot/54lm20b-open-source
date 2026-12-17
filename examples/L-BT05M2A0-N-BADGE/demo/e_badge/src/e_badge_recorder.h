#ifndef E_BADGE_RECORDER_H
#define E_BADGE_RECORDER_H

#include "lvgl.h"
#include <stdbool.h>
#include <stdint.h>

/** Create the recorder/history overlay once; all calls belong to LVGL's thread. */
lv_obj_t *e_badge_recorder_create(lv_obj_t *parent, void (*back)(void), uint32_t (*fault_count)(void));
void e_badge_recorder_set_theme(bool night);
void e_badge_recorder_open(void);
/** Initialize the shared recording service after board power initialization. */
int e_badge_recorder_init(void);
/** Poll immutable service snapshots and animate the visible recording page. */
void e_badge_recorder_poll(uint32_t now);

#endif
