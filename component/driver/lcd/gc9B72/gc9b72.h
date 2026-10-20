#ifndef GC9B72_H
#define GC9B72_H
#include <stdbool.h>
#include <stdint.h>

#define DISP_HOR_RES 360
#define DISP_VER_RES 360
#define DISP_BUF_LINES 40
#define DISP_BUF_SIZE (DISP_HOR_RES * DISP_BUF_LINES)

struct gc9b72_area { int16_t x1, y1, x2, y2; };
int gc9b72_init(void);
/* Internal synchronous API: inclusive coordinates, contiguous pixels.
 * NULL colors selects solid fill. swap_bytes describes input storage only.
 * Caller serializes access from the UI thread. */
int gc9b72_write_area(const struct gc9b72_area *area,
                       const uint16_t *colors, uint16_t solid_rgb565, bool swap_bytes);
/* colors points at the region's top-left pixel in a larger source buffer.
 * stride_pixels is the source row spacing, not the transmitted region width. */
int gc9b72_write_area_strided(const struct gc9b72_area *area,
                              const uint16_t *colors, uint16_t stride_pixels,
                              uint16_t solid_rgb565, bool swap_bytes);
int gc9b72_fill(uint16_t rgb565);
int gc9b72_set_brightness(uint8_t percent);
uint8_t gc9b72_get_brightness(void);
/* Requested bus frequency; not a measured clock frequency. */
uint32_t gc9b72_get_configured_frequency(void);
#endif
