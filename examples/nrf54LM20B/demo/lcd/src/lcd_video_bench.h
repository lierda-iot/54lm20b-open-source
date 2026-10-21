#pragma once
#include <stdint.h>

/* Reuses a full-screen numeric RGB565 buffer, synchronous writes only. */
int lcd_video_bench_run(uint16_t *pixels);
