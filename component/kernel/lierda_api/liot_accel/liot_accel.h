#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Signed measurements in the sensor frame, in milligravity. */
struct liot_accel_sample {
    int16_t x, y, z;
};

/* Single owner, thread context. No writes until the device ID is verified. */
int liot_accel_set_active(bool active);
int liot_accel_read(struct liot_accel_sample *sample);
