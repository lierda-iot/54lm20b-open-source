#include "gsensor_motion.h"
#include <math.h>
#include <stdlib.h>

#define RAD_TO_DEG 57.29578f
#define LIMIT_PX 65.0f
#define CAL_SAMPLES 20

void gs_motion_reset(struct gs_motion *m)
{
    /* Keep only the confirmed zero across page visits. */
    *m = (struct gs_motion){ .zero_x = m->zero_x, .zero_y = m->zero_y };
}

void gs_motion_calibrate(struct gs_motion *m, uint32_t now)
{
    if (!m->valid) return;
    m->notice = GS_CALIBRATING;
    m->notice_ms = now;
    m->count = 0;
    m->shock = false;
}

void gs_motion_bounce(struct gs_motion *m, uint32_t now)
{
    if (!m->valid || m->notice == GS_CALIBRATING) return;
    m->vx = m->x > 0 ? -1150.f : 1150.f;
    m->vy = m->y > 0 ? -1450.f : 1450.f;
    m->cooling = true;
    m->bounce_ms = now;
    m->shock = false;
}

static void calibrate(struct gs_motion *m, struct liot_accel_sample s, uint32_t now)
{
    /* Ignore the tap itself; reject rotation or acceleration during averaging. */
    uint32_t elapsed = now - m->notice_ms;
    if (elapsed < 160) return;
    if (!m->count) {
        m->reference = s;
        m->sum_x = m->sum_y = 0;
    }
    int norm2 = s.x * s.x + s.y * s.y + s.z * s.z;
    if (elapsed > 1200 || norm2 < 900*900 || norm2 > 1100*1100 ||
        abs(s.x) > 350 || abs(s.y) > 350 ||
        abs(s.x - m->reference.x) > 45 || abs(s.y - m->reference.y) > 45 ||
        abs(s.z - m->reference.z) > 60) {
        m->notice = GS_UNSTEADY;
    } else {
        m->sum_x += s.x;
        m->sum_y += s.y;
        if (++m->count < CAL_SAMPLES) return;
        m->gx = m->zero_x = (float)m->sum_x / CAL_SAMPLES;
        m->gy = m->zero_y = (float)m->sum_y / CAL_SAMPLES;
        m->x = m->y = m->vx = m->vy = 0;
        m->notice = GS_CALIBRATED;
    }
    m->notice_ms = now;
}

static void detect_shake(struct gs_motion *m, float dx, float dy, float dz, uint32_t now)
{
    if (m->cooling && now - m->bounce_ms < 900) return;
    m->cooling = false;
    float delta2 = dx*dx + dy*dy + dz*dz;
    if (m->shock && now - m->shock_ms > 380) m->shock = false;
    if (delta2 < 550.f * 550.f) return;
    if (!m->shock) {
        m->shock_ms = now;
        m->shock_x = dx;
        m->shock_y = dy;
        m->shock_z = dz;
        m->shock = true;
    } else if (now - m->shock_ms >= 80 &&
               dx*m->shock_x + dy*m->shock_y + dz*m->shock_z < 0.f) {
        /* A single large tilt can exceed the threshold for several samples. */
        gs_motion_bounce(m, now);
    }
}

static int degrees(float axis, float other, float z)
{
    float a = atan2f(axis, sqrtf(other * other + z * z)) * RAD_TO_DEG;
    return (int)(a + (a < 0 ? -0.5f : 0.5f));
}

/* Damped spring with a circular stop. Reflect only outward radial velocity. */
static void move_ball(struct gs_motion *m, float dt)
{
    float tx = 2.8f * m->angle_x, ty = 2.8f * m->angle_y;
    float length = sqrtf(tx * tx + ty * ty);
    if (length > LIMIT_PX) {
        tx *= LIMIT_PX / length;
        ty *= LIMIT_PX / length;
    }
    m->vx += ((tx - m->x) * 105.f - 12.f * m->vx) * dt;
    m->vy += ((ty - m->y) * 105.f - 12.f * m->vy) * dt;
    m->x += m->vx * dt;
    m->y += m->vy * dt;
    float r2 = m->x * m->x + m->y * m->y;
    if (r2 <= LIMIT_PX * LIMIT_PX) return;
    float r = sqrtf(r2), nx = m->x / r, ny = m->y / r;
    m->x = nx * LIMIT_PX;
    m->y = ny * LIMIT_PX;
    float v = m->vx * nx + m->vy * ny;
    if (v > 0) {
        m->vx -= 1.65f * v * nx;
        m->vy -= 1.65f * v * ny;
    }
}

void gs_motion_sample(struct gs_motion *m, struct liot_accel_sample s, uint32_t now)
{
    uint32_t dt = now - m->last_ms;
    if (!m->valid || dt > 150) {
        if (m->notice == GS_CALIBRATING) {
            m->notice = GS_UNSTEADY;
            m->notice_ms = now;
        }
        m->gx = s.x;
        m->gy = s.y;
        m->gz = s.z;
        m->valid = true;
        m->shock = false;
        dt = 20;
    }
    m->last_ms = now;
    float dx = s.x - m->gx, dy = s.y - m->gy, dz = s.z - m->gz;
    float alpha = dt / (70.f + dt);
    m->gx += dx * alpha;
    m->gy += dy * alpha;
    m->gz += dz * alpha;
    if (m->notice == GS_CALIBRATING) {
        calibrate(m, s, now);
    } else {
        if (now - m->notice_ms >= 1200) m->notice = GS_READY;
        detect_shake(m, dx, dy, dz, now);
    }
    float x = m->gx - m->zero_x, y = m->gy - m->zero_y;
    m->angle_x = degrees(x, y, m->gz);
    m->angle_y = degrees(y, x, m->gz);
    move_ball(m, (dt < 40 ? dt : 40) * 0.001f);
}
