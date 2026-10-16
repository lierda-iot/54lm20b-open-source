#ifndef BL6178_H
#define BL6178_H

#include <zephyr/kernel.h>
#include "lvgl.h"

#define BL6178_I2C_ADDR 0x2C

int bl6178_init(void);
void bl6178_lvgl_register(void);

struct bl6178_input_status {
    lv_point_t point;
    bool pressed;
    uint32_t presses;
    uint32_t releases;
};

/* UI thread only: snapshot of input delivered to LVGL, not raw I2C frames. */
void bl6178_get_input_status(struct bl6178_input_status *status);

#endif /* BL6178_H */
