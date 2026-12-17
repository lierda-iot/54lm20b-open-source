#include "da228ec.h"
#include "gesture.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(badge_app, LOG_LEVEL_INF);

#define POWERUP_MS 100
#define SETTLE_MS 20
#define RETRY_MS 1000
#define GAP_MS 15
#define QUEUE_SIZE 32
#define MG_MIN (-4000)
#define MG_MAX 3998
#define SENSOR_PRIORITY 4
#define INFERENCE_PRIORITY 6

struct sample {
    uint64_t ms;
    atomic_val_t generation;
    int16_t xyz[AXES];
};

K_MSGQ_DEFINE(s_samples, sizeof(struct sample), QUEUE_SIZE, 4);
K_MUTEX_DEFINE(s_publish);
static atomic_t s_generation;
static enum device_status s_status = PREPARING;
static uint32_t s_sequence;

static void publish_status(enum device_status status)
{
    if (s_status == status) {
        return;
    }
    s_status = status;
    const struct result record = {.type = STATUS, .code = status, .ms = k_uptime_get()};
    send_ble(&record);
    send_usb(&record);
    LOG_INF("设备状态 %d", status);
}

/* 发布与清窗使用同一短临界区，丢弃处理中已过期的结果。 */
static void invalidate(enum device_status reason)
{
    k_mutex_lock(&s_publish, K_FOREVER);
    atomic_inc(&s_generation);
    k_msgq_purge(&s_samples);
    publish_status(reason);
    k_mutex_unlock(&s_publish);
}

static bool valid_axis(int32_t mg)
{
    return mg >= MG_MIN && mg <= MG_MAX;
}

static void sample_thread(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    bool configure = true;
    int64_t next = 0;
    int64_t previous = 0;
    for (;;) {
        if (configure) {
            bool changed = false;
            if (da228ec_configure(&changed)) {
                invalidate(INIT_ERROR);
                k_msleep(RETRY_MS);
                continue;
            }
            if (changed) {
                k_msleep(SETTLE_MS);
            }
            LOG_INF("DA228EC 100 Hz，量程 4g");
            configure = false;
            next = k_uptime_get();
            previous = 0;
        }
        k_sleep(K_TIMEOUT_ABS_MS(next));
        const int64_t now = k_uptime_get();
        if (now >= next + PERIOD_MS || (previous && (now <= previous || now - previous > GAP_MS))) {
            invalidate(PREPARING);
            next = now;
        }
        next += PERIOD_MS;
        previous = now;
        struct accel_axes mg = {0};
        if (da228ec_read(&mg) || !valid_axis(mg.x) || !valid_axis(mg.y) || !valid_axis(mg.z)) {
            invalidate(READ_ERROR);
            configure = true;
            k_sleep(K_TIMEOUT_ABS_MS(next));
            continue;
        }
        const struct sample sample = {
            .ms = now, .generation = atomic_get(&s_generation),
            .xyz = {mg.x, mg.y, mg.z},
        };
        if (k_msgq_put(&s_samples, &sample, K_NO_WAIT)) {
            invalidate(PREPARING);
        }
    }
}

static void inference_thread(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    struct sample sample = {0};
    atomic_val_t generation = -1;
    int64_t retry_after = 0;
    bool ready = false;
    for (;;) {
        if (k_msgq_get(&s_samples, &sample, K_FOREVER) ||
            sample.generation != atomic_get(&s_generation) || (int64_t)sample.ms < retry_after) {
            continue;
        }
        if (generation != sample.generation) {
            reset_motion();
            ready = false;
            if (init_model()) {
                invalidate(MODEL_ERROR);
                retry_after = k_uptime_get() + RETRY_MS;
                continue;
            }
            generation = sample.generation;
        }
        track_motion(sample.xyz, sample.ms, ready);
        struct prediction prediction = {0};
        const int64_t start = k_uptime_get();
        const int rc = feed_model(sample.xyz, &prediction);
        const int64_t now = k_uptime_get();
        if (rc < 0 || now - (int64_t)sample.ms >= INFERENCE_MS) {
            LOG_ERR("模型执行失败或超时 %d", rc);
            invalidate(MODEL_ERROR);
            retry_after = now + RETRY_MS;
            continue;
        }
        if (0 == rc) {
            continue;
        }
        write_debug("INFER_MS,%d", (int)(now - start));
        k_mutex_lock(&s_publish, K_FOREVER);
        if (generation == atomic_get(&s_generation)) {
            if (!ready) {
                LOG_INF("模型推理就绪，首窗耗时 %d ms", (int)(now - start));
                ready = true;
                publish_status(READY);
            }
            if (confirm_action(&prediction, sample.ms)) {
                const struct result event = {
                    .type = EVENT, .code = prediction.action, .seq = s_sequence++,
                    .ms = k_uptime_get(), .confidence = (uint8_t)(prediction.best * 100 + 0.5f),
                };
                send_ble(&event);
                send_usb(&event);
                LOG_INF("手势 %u 置信度 %u", (unsigned)event.code, (unsigned)event.confidence);
            }
        }
        k_mutex_unlock(&s_publish);
    }
}

K_THREAD_DEFINE(s_sample_thread, 3072, sample_thread, NULL, NULL, NULL, SENSOR_PRIORITY, 0, POWERUP_MS);
K_THREAD_DEFINE(s_inference_thread, 8192, inference_thread, NULL, NULL, NULL, INFERENCE_PRIORITY, 0, 0);

int main(void)
{
    LOG_INF("BADGE 手势识别应用启动");
    return 0;
}
