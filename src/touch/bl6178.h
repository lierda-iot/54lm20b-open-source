#ifndef BL6178_H
#define BL6178_H

#include <zephyr/kernel.h>
#include "lvgl.h"

#define BL6178_I2C_ADDR 0x2C

int bl6178_init(void);
void bl6178_lvgl_register(void);

#endif /* BL6178_H */