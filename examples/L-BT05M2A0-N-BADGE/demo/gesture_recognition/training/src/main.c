#include "capture.h"
#include "da228ec.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(gesture_capture, LOG_LEVEL_INF);

#define POWERUP_WAIT_MS 100
#define SENSOR_SETTLE_MS 20
#define INIT_RETRY_MS 1000

static struct k_spinlock s_sample_lock;
static struct capture_sample s_latest = {.state = CAPTURE_STARTING};

void capture_snapshot(struct capture_sample *sample)
{
    if (sample == NULL) {
        return;
    }

    const k_spinlock_key_t key = k_spin_lock(&s_sample_lock);
    *sample = s_latest;
    k_spin_unlock(&s_sample_lock, key);
}

static void publish_sample(const struct capture_sample *sample, int error)
{
    const k_spinlock_key_t key = k_spin_lock(&s_sample_lock);
    const bool state_changed = s_latest.state != sample->state;
    const uint32_t state_sequence = s_latest.state_sequence + state_changed;

    s_latest = *sample;
    s_latest.state_sequence = state_sequence;
    k_spin_unlock(&s_sample_lock, key);

    capture_serial_wake();
    capture_ble_publish(sample);
    if (state_changed && sample->state == CAPTURE_VALID) {
        LOG_INF("DA228EC 采集就绪，应用采样 100 Hz");
    } else if (state_changed) {
        LOG_WRN("DA228EC 采集状态 %d，错误 %d", sample->state, error);
    }
}

static void configure_sensor(void)
{
    for (;;) {
        bool changed = false;
        const int result = da228ec_configure(&changed);

        if (result == 0) {
            if (changed) {
                k_msleep(SENSOR_SETTLE_MS);
            }
            return;
        }

        const struct capture_sample fault = {
            .captured_ms = (uint64_t)k_uptime_get(),
            .state = CAPTURE_INIT_ERROR,
        };

        publish_sample(&fault, result);
        k_msleep(INIT_RETRY_MS);
    }
}

int main(void)
{
    k_msleep(POWERUP_WAIT_MS);
    configure_sensor();

    const int64_t start_ms = k_uptime_get();
    int64_t next_ms = start_ms;
    bool verify_config = false;

    for (;;) {
        k_sleep(K_TIMEOUT_ABS_MS(next_ms));
        if (verify_config) {
            configure_sensor();
        }

        const int64_t now_ms = k_uptime_get();
        const int64_t slot = (now_ms - start_ms) / CAPTURE_SAMPLE_PERIOD_MS;
        struct capture_sample sample = {
            .captured_ms = (uint64_t)now_ms,
            .sequence = (uint32_t)slot,
        };
        const int result = da228ec_read(&sample.mg);

        verify_config = result != 0;
        sample.state = verify_config ? CAPTURE_READ_ERROR : CAPTURE_VALID;
        publish_sample(&sample, result);
        next_ms = start_ms + (slot + 1) * CAPTURE_SAMPLE_PERIOD_MS;
    }
}
