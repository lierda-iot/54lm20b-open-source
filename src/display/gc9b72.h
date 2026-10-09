#ifndef GC9B72_H
#define GC9B72_H

#include <zephyr/kernel.h>
#include "lvgl.h"

#define DISP_HOR_RES 360
#define DISP_VER_RES 360
#define DISP_BUF_LINES 40
#define DISP_BUF_SIZE (DISP_HOR_RES * DISP_BUF_LINES)

int gc9b72_init(void);
void gc9b72_lvgl_register(void);
void gc9b72_set_brightness(uint8_t percent);

#endif /* GC9B72_H */
