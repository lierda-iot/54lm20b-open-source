#pragma once

#include <stdint.h>

#define DIAL_SIZE 360
#define DIAL_ROWS 12

/* 用原生 RGB565 数值覆盖从 first_y 起的完整图带。 */
void draw_dial_strip(uint16_t *pixels, int first_y);
