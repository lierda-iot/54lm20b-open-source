#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "gc9b72.h"

/* Fixed background clears previous digits; above the ball motion bounds. */
static const struct gc9b72_area lcd_fps_area = {72, 42, 287, 67};

/* 5x7 font: digits, F, P, S, dot, dash, space. No LVGL or extra framebuffer. */
static inline void lcd_draw_fps(uint16_t *pixels, uint32_t hundredths, bool ready)
{
    static const uint8_t font[][7] = {
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
        {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
        {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
        {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14},
        {31,16,16,30,16,16,16}, {30,17,17,30,16,16,16},
        {15,16,16,14,1,1,30}, {0,0,0,0,0,6,6},
        {0,0,0,31,0,0,0}, {0,0,0,0,0,0,0},
    };
    char text[24];
    if (ready) {
        snprintf(text, sizeof(text), "FPS %u.%02u", hundredths / 100U,
                 hundredths % 100U);
    } else {
        snprintf(text, sizeof(text), "FPS --.--");
    }
    size_t length = 0;
    while (text[length]) { ++length; }
    const int left = (DISP_HOR_RES - (int)length * 12) / 2;
    const int top = 48;
    for (int y = top - 6; y < top + 20; ++y) {
        for (int x = lcd_fps_area.x1; x <= lcd_fps_area.x2; ++x) {
            pixels[y * DISP_HOR_RES + x] = 0x18e3; /* Quiet, dark background. */
        }
    }
    for (size_t i = 0; i < length; ++i) {
        char c = text[i];
        unsigned glyph = c >= '0' && c <= '9' ? (unsigned)(c - '0') :
                         c == 'F' ? 10 : c == 'P' ? 11 : c == 'S' ? 12 :
                         c == '.' ? 13 : c == '-' ? 14 : 15;
        for (int y = 0; y < 14; ++y) {
            for (int x = 0; x < 10; ++x) {
                if (font[glyph][y / 2] & (1U << (4 - x / 2))) {
                    pixels[(top + y) * DISP_HOR_RES + left + i * 12 + x] = 0xce59;
                }
            }
        }
    }
}
