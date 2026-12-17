#ifndef BADGE_ACCEL_MONITOR_H
#define BADGE_ACCEL_MONITOR_H

#include <stdint.h>

enum accel_state {
    ACCEL_STARTING,
    ACCEL_INIT_ERROR,
    ACCEL_READ_ERROR,
    ACCEL_VALID,
};

struct accel_axes {
    int32_t x;
    int32_t y;
    int32_t z;
};

struct accel_sample {
    struct accel_axes mg;
    int64_t captured_ms;
    uint32_t sequence;
    uint32_t state_sequence;
    enum accel_state state;
};

void accel_snapshot(struct accel_sample *sample);

#endif
