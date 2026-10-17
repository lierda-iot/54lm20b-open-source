#ifndef BL6178_H
#define BL6178_H
#include <stdbool.h>
#include <stdint.h>
#define BL6178_I2C_ADDR 0x2C
struct bl6178_point { int16_t x, y; };
struct bl6178_sample { struct bl6178_point point; bool pressed; };
struct bl6178_input_status {
    struct bl6178_point point;
    bool pressed;
    uint32_t presses, releases;
};
int bl6178_init(void);
/* UI thread only, one consumer; retains deferred-release behavior. */
void bl6178_read_input(struct bl6178_sample *sample);
void bl6178_get_input_status(struct bl6178_input_status *status);
#endif
