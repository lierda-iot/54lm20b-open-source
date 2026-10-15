#ifndef GC9B72_H
#define GC9B72_H

#include <zephyr/kernel.h>
#include "lvgl.h"

#define DISP_HOR_RES 360
#define DISP_VER_RES 360
#define DISP_BUF_LINES 40
#define DISP_BUF_SIZE (DISP_HOR_RES * DISP_BUF_LINES)

int gc9b72_init(void);
/* Full-screen fill with a numeric RGB565 color; call from the UI thread. */
int gc9b72_fill(uint16_t rgb565);
void gc9b72_lvgl_register(void);
int gc9b72_set_brightness(uint8_t percent);
/* Last successfully applied PWM duty, not a measured optical brightness. */
uint8_t gc9b72_get_brightness(void);

#endif /* GC9B72_H */
