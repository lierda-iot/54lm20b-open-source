/** @file cst820.c
 * @brief Zephyr I2C/GPIO acquisition; no I2C work runs in interrupt context.
 */
#include "cst820.h"
#include "cst820_protocol.h"
#include <errno.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(cst820, LOG_LEVEL_INF);
#define USER_NODE DT_PATH(zephyr_user)
static const struct device *const bus = DEVICE_DT_GET(DT_NODELABEL(i2c22));
static const struct gpio_dt_spec reset = GPIO_DT_SPEC_GET(USER_NODE, touch_reset_gpios);
static const struct gpio_dt_spec interrupt = GPIO_DT_SPEC_GET(USER_NODE, touch_int_gpios);
static struct gpio_callback irq_callback;
K_SEM_DEFINE(wake, 0, 1);
K_MSGQ_DEFINE(events, sizeof(struct cst820_sample), 32, 4);
K_THREAD_STACK_DEFINE(worker_stack, 2048);
static struct k_thread worker;
static struct k_spinlock status_lock;
static struct cst820_input_status status;
static atomic_t faults;
static bool initialized;
/* Only the UI thread accesses delivered; only acquisition accesses blocked. */
static struct cst820_sample delivered;
static bool blocked;
static struct cst820_sample latest;

static void cst820_publish(struct cst820_sample sample)
{
    sample.timestamp_ms = k_uptime_get_32();
    k_spinlock_key_t key = k_spin_lock(&status_lock);
    bool changed = sample.pressed != status.pressed;
    bool overflow = false;
    if (changed)
    {
        if (sample.pressed)
        {
            ++status.presses;
        }
        else
        {
            ++status.releases;
        }
    }
    status.point = sample.point;
    status.pressed = sample.pressed;
    latest = sample;
    /* Retain every DOWN/UP, but coalesce MOVE reports in the latest snapshot.
     * A long drag must not overflow the queue while LVGL is flushing pixels. */
    if (changed && k_msgq_put(&events, &sample, K_NO_WAIT) != 0)
    {
        atomic_inc(&faults);
        blocked = true;
        overflow = true;
        k_msgq_purge(&events);
        latest.pressed = false;
        status.pressed = false;
        (void)k_msgq_put(&events, &latest, K_NO_WAIT);
    }
    k_spin_unlock(&status_lock, key);
    if (changed)
    {
        LOG_INF("Touch %s: x=%d y=%d", sample.pressed ? "DOWN" : "UP", sample.point.x,
                sample.point.y);
    }
    if (overflow)
    {
        LOG_WRN("Touch queue overflow; contact cancelled, lift to retry");
    }
}

static void cst820_acquire(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    struct cst820_sample sample = {0};
    bool read_failed = false;
    while (true)
    {
        (void)k_sem_take(&wake, K_MSEC(20));
        uint8_t frame[7];
        int ret = i2c_burst_read(bus, CST820_I2C_ADDR, 0x00, frame, sizeof(frame));
        if (ret == 0)
        {
            ret = cst820_decode(frame, sizeof(frame), &sample);
        }
        if (ret < 0)
        {
            if (!read_failed)
            {
                atomic_inc(&faults);
                blocked = true;
                sample.pressed = false;
                cst820_publish(sample);
                LOG_WRN("Touch read/coordinate error %d; lift to retry", ret);
            }
            read_failed = true;
            continue;
        }
        read_failed = false;
        if (blocked)
        {
            if (sample.pressed)
            {
                continue;
            }
            blocked = false;
        }
        if (sample.pressed)
        {
            int16_t x = sample.point.x;
            int16_t y = sample.point.y;
            if (IS_ENABLED(CONFIG_CST820_SWAP_XY))
            {
                sample.point.x = y;
                sample.point.y = x;
            }
            if (IS_ENABLED(CONFIG_CST820_MIRROR_X))
            {
                sample.point.x = CST820_PANEL_WIDTH - 1 - sample.point.x;
            }
            if (IS_ENABLED(CONFIG_CST820_MIRROR_Y))
            {
                sample.point.y = CST820_PANEL_HEIGHT - 1 - sample.point.y;
            }
        }
        cst820_publish(sample);
    }
}

static void cst820_irq(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    ARG_UNUSED(dev);
    ARG_UNUSED(cb);
    ARG_UNUSED(pins);
    k_sem_give(&wake);
}

int cst820_init(void)
{
    if (initialized)
    {
        return 0;
    }
    if (!device_is_ready(bus) || !gpio_is_ready_dt(&reset) || !gpio_is_ready_dt(&interrupt))
    {
        return -ENODEV;
    }
    int ret = gpio_pin_configure_dt(&reset, GPIO_OUTPUT_ACTIVE);
    if (ret < 0)
    {
        return ret;
    }
    k_msleep(200);
    ret = gpio_pin_set_dt(&reset, 0);
    if (ret < 0)
    {
        return ret;
    }
    k_msleep(200);
    uint8_t id = 0;
    for (unsigned attempt = 0; attempt < 3; ++attempt)
    {
        ret = i2c_reg_read_byte(bus, CST820_I2C_ADDR, 0xA7, &id);
        if (ret == 0)
        {
            break;
        }
        k_msleep(20);
    }
    if (ret < 0)
    {
        LOG_ERR("CST820 probe failed at 0x15: %d; check 3.3V I/O and wiring", ret);
        return ret;
    }
    ret = gpio_pin_configure_dt(&interrupt, GPIO_INPUT);
    if (ret < 0)
    {
        return ret;
    }
    gpio_init_callback(&irq_callback, cst820_irq, BIT(interrupt.pin));
    ret = gpio_add_callback(interrupt.port, &irq_callback);
    if (ret < 0)
    {
        return ret;
    }
    ret = gpio_pin_interrupt_configure_dt(&interrupt, GPIO_INT_EDGE_TO_ACTIVE);
    if (ret < 0)
    {
        (void)gpio_remove_callback(interrupt.port, &irq_callback);
        return ret;
    }
    initialized = true;
    k_thread_create(&worker, worker_stack, K_THREAD_STACK_SIZEOF(worker_stack), cst820_acquire,
                    NULL, NULL, NULL, 5, 0, K_NO_WAIT);
    k_thread_name_set(&worker, "cst820");
    LOG_INF("CST820 ready: addr=0x15 ID[0xA7]=0x%02x, IRQ + 20ms polling", id);
    return 0;
}

void cst820_read_input(struct cst820_sample *sample)
{
    if (!sample)
    {
        return;
    }
    /* Serialize queue/snapshot selection with publication to preserve edges. */
    k_spinlock_key_t key = k_spin_lock(&status_lock);
    if (k_msgq_get(&events, &delivered, K_NO_WAIT) != 0)
    {
        delivered = latest;
    }
    *sample = delivered;
    k_spin_unlock(&status_lock, key);
}

void cst820_get_input_status(struct cst820_input_status *out)
{
    if (!out)
    {
        return;
    }
    k_spinlock_key_t key = k_spin_lock(&status_lock);
    *out = status;
    k_spin_unlock(&status_lock, key);
}

uint32_t cst820_get_fault_count(void)
{
    return (uint32_t)atomic_get(&faults);
}
