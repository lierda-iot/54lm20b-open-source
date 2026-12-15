#include "accel_monitor.h"
#include "da228ec.h"

#include <stdbool.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(accel_monitor, LOG_LEVEL_INF);

#define SAMPLE_PERIOD_MS 100
#define POWERUP_WAIT_MS 100
#define SENSOR_SETTLE_MS 130
#define INIT_RETRY_MS 1000

static struct k_spinlock sample_lock;
static struct accel_sample latest = {.state = ACCEL_STARTING};

void accel_snapshot(struct accel_sample *sample)
{
    const k_spinlock_key_t key = k_spin_lock(&sample_lock);

    *sample = latest;
    k_spin_unlock(&sample_lock, key);
}

static void publish(const struct accel_axes *sample, enum accel_state state, int error)
{
    const int64_t captured = k_uptime_get();
    const k_spinlock_key_t key = k_spin_lock(&sample_lock);
    const enum accel_state previous = latest.state;

    if (sample != NULL) {
        latest.mg = *sample;
    }
    latest.captured_ms = captured;
    latest.state = state;
    latest.sequence++;
    if (previous != state) {
        latest.state_sequence++;
    }
    k_spin_unlock(&sample_lock, key);

    if (previous != state) {
        if (state == ACCEL_VALID) {
            LOG_INF("DA228EC 数据有效");
        } else {
            LOG_WRN("DA228EC %s失败: %d",
                    state == ACCEL_INIT_ERROR ? "初始化" : "读取", error);
        }
    }
}

int main(void)
{
    bool verified = false;
    bool need_configure = true;

    k_msleep(POWERUP_WAIT_MS);
    int64_t next_sample = k_uptime_get();

    for (;;) {
        if (need_configure) {
            bool changed;
            int result = da228ec_configure(&changed);

            if (result != 0) {
                publish(NULL, verified ? ACCEL_READ_ERROR : ACCEL_INIT_ERROR, result);
                k_msleep(verified ? SAMPLE_PERIOD_MS : INIT_RETRY_MS);
                next_sample = k_uptime_get();
                continue;
            }
            if (changed || !verified) {
                k_msleep(SENSOR_SETTLE_MS);
                next_sample = k_uptime_get();
            }
            verified = true;
            need_configure = false;
        }

        struct accel_axes sample;
        int result = da228ec_read(&sample);

        if (result == 0) {
            publish(&sample, ACCEL_VALID, 0);
        } else {
            publish(NULL, ACCEL_READ_ERROR, result);
            need_configure = true;
        }
        next_sample += SAMPLE_PERIOD_MS;
        int64_t now = k_uptime_get();

        if (next_sample <= now) {
            next_sample += ((now - next_sample) / SAMPLE_PERIOD_MS + 1) * SAMPLE_PERIOD_MS;
        }
        k_sleep(K_TIMEOUT_ABS_MS(next_sample));
    }
}
