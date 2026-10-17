#pragma once

#include <stdint.h>

/* Owns the supplied full-screen buffer until a display error occurs. */
int lcd_animation_run(uint16_t *pixels);
