#pragma once

#include "liot_accel.h"

/* Screen frame: positive X right, positive Y down. */
enum gs_notice { GS_READY, GS_CALIBRATING, GS_CALIBRATED, GS_UNSTEADY };

struct gs_motion {
    float gx, gy, gz;
    float zero_x, zero_y;
    float x, y, vx, vy;
    int angle_x, angle_y;
    bool valid;
    uint32_t last_ms, notice_ms, shock_ms, bounce_ms;
    bool shock, cooling;
    float shock_x, shock_y, shock_z;
    enum gs_notice notice;
    struct liot_accel_sample reference;
    int32_t sum_x, sum_y;
    uint8_t count;
};

void gs_motion_reset(struct gs_motion *m);
void gs_motion_calibrate(struct gs_motion *m, uint32_t now);
void gs_motion_bounce(struct gs_motion *m, uint32_t now);
void gs_motion_sample(struct gs_motion *m, struct liot_accel_sample s, uint32_t now);
