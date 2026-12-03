#ifndef BL6178_H
#define BL6178_H
#include <stdbool.h>
#include <stdint.h>
#define BL6178_I2C_ADDR 0x2C
/* Existing touch panel bounds; independent of a particular LCD driver. */
#define BL6178_PANEL_WIDTH 360
#define BL6178_PANEL_HEIGHT 360
struct bl6178_point { int16_t x, y; };
struct bl6178_sample { struct bl6178_point point; bool pressed; };
struct bl6178_input_status {
    struct bl6178_point point;
    bool pressed;
    uint32_t presses, releases;
};
int bl6178_init(void);
/* Atomic count of invalid-frame/unrecoverable-read cancellations. A diagnostic
 * must not treat these synthetic releases as successful physical taps. */
uint32_t bl6178_get_fault_count(void);
/* UI thread only, one consumer; retains deferred-release behavior. */
void bl6178_read_input(struct bl6178_sample *sample);
void bl6178_get_input_status(struct bl6178_input_status *status);
#endif
