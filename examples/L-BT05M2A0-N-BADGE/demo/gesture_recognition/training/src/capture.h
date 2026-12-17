#ifndef BADGE_GESTURE_CAPTURE_H
#define BADGE_GESTURE_CAPTURE_H

#include <stdint.h>

#define CAPTURE_SAMPLE_PERIOD_MS 10

enum capture_state {
    CAPTURE_STARTING,
    CAPTURE_INIT_ERROR,
    CAPTURE_READ_ERROR,
    CAPTURE_VALID,
};

struct accel_axes {
    int32_t x;
    int32_t y;
    int32_t z;
};

struct capture_sample {
    struct accel_axes mg;
    uint64_t captured_ms;
    uint32_t sequence;
    uint32_t state_sequence;
    enum capture_state state;
};

void capture_snapshot(struct capture_sample *sample);
void capture_serial_wake(void);
void capture_ble_publish(const struct capture_sample *sample);

#endif
