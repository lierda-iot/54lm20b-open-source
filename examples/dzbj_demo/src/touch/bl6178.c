#include "bl6178.h"
#include "../display/gc9b72.h"

#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(bl6178, LOG_LEVEL_INF);

/* --- I2C device --- */
static const struct device *i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c22));

/* --- GPIO pins --- */
static const struct gpio_dt_spec tp_rst =
    GPIO_DT_SPEC_GET(DT_ALIAS(tp_rst), gpios);

#define TP_INT_PORT DT_NODELABEL(gpio1)
#define TP_INT_PIN  10

static const struct device *tp_int_port = DEVICE_DT_GET(TP_INT_PORT);
static struct gpio_callback tp_int_cb_data;

/* --- Touch data message queue --- */
struct tp_data {
    uint16_t x;
    uint16_t y;
    uint8_t  touch_cnt;
};

K_MSGQ_DEFINE(touch_msgq, sizeof(struct tp_data), 8, 4);

static atomic_t release_pending;
static struct k_work tp_work;
static struct k_work_delayable tp_retry_work;
static uint8_t tp_retry_attempt;
static struct bl6178_input_status input_status;

void bl6178_get_input_status(struct bl6178_input_status *status)
{
    *status = input_status;
}

#if defined(CONFIG_APP_TOUCH_POLL_TEST) && CONFIG_APP_TOUCH_POLL_TEST
static struct k_work_delayable tp_poll_work;
static atomic_t tp_irq_count;
/* Only the system workqueue accesses the following frame/counter fields. */
static struct {
    uint32_t reads;
    uint32_t errors;
    uint32_t invalid;
    uint32_t valid;
    uint32_t releases;
    int last_ret;
    bool has_frame;
    uint8_t frame[8];
} tp_diag;
#endif

/*
 * BL6178 register definitions (from liot_tpDev_BL6178.c)
 *
 * Touch data read from reg 0x01:
 *   buf[0] = TD_STATUS: low 4 bits = touch point count
 *   buf[1] = gesture code (unused)
 *   buf[2..7] = point 0 data (6 bytes per point):
 *     [0]: EventFlag[7:6] | XH[5:0]
 *     [1]: XL[7:0]
 *     [2]: TouchID[7:4] | YH[3:0]
 *     [3]: YL[7:0]
 *     [4]: reserved
 *     [5]: reserved
 */
#define BL6178_REG_TD_STATUS     0x01
#define BL6178_REG_WORK_MODE     0x00
#define BL6178_REG_CHIP_ID       0xB8
#define BL6178_CMD_RW_REGISTER   0x0A
#define BL6178_CHIP_ID_VAL       0x23
#define BL6178_TOUCH_HEAD_LEN    2
#define BL6178_POINT_DATA_LEN    6
#define BL6178_READ_LEN          (BL6178_TOUCH_HEAD_LEN + BL6178_POINT_DATA_LEN)
/* Conservative bring-up values; vendor reset timing still needs confirmation. */
#define BL6178_RESET_READY_MS    200
#define BL6178_ID_READ_ATTEMPTS  3
#define BL6178_READ_RETRIES      2U

static int bl6178_read_chip_id(uint8_t *chip_id)
{
    /* Reference init: write 0A F5 B8, then read the result through reg 00. */
    const uint8_t cmd[] = {
        BL6178_CMD_RW_REGISTER,
        (uint8_t)~BL6178_CMD_RW_REGISTER,
        BL6178_REG_CHIP_ID,
    };
    int ret = i2c_write(i2c_dev, cmd, sizeof(cmd), BL6178_I2C_ADDR);

    if (ret < 0) {
        LOG_WRN("BL6178 ID command write (0A F5 B8) failed: %d", ret);
        return ret;
    }
    ret = i2c_reg_read_byte(i2c_dev, BL6178_I2C_ADDR,
                           BL6178_REG_WORK_MODE, chip_id);
    if (ret < 0) {
        LOG_WRN("BL6178 ID response read (reg 0x00) failed: %d", ret);
    } else if (*chip_id != BL6178_CHIP_ID_VAL) {
        /* Reference get_ic_info() reads B8 directly, unlike its init(). */
        uint8_t direct_id;
        int direct_ret = i2c_reg_read_byte(i2c_dev, BL6178_I2C_ADDR,
                                          BL6178_REG_CHIP_ID, &direct_id);

        if (direct_ret == 0) {
            LOG_INF("BL6178 ID comparison: command=0x%02X direct_B8=0x%02X",
                    *chip_id, direct_id);
            if (direct_id == BL6178_CHIP_ID_VAL) {
                *chip_id = direct_id;
            }
        } else {
            LOG_WRN("BL6178 direct ID read (reg 0xB8) failed: %d", direct_ret);
        }
    }
    return ret;
}

/* Invalid data or failed reads must not leave LVGL permanently pressed. */
static void tp_cancel_touch(void)
{
    struct tp_data stale;

    while (k_msgq_get(&touch_msgq, &stale, K_NO_WAIT) == 0) {}
    atomic_set(&release_pending, 1);
}

static void tp_retry_handler(struct k_work *work)
{
    (void)work;
    k_work_submit(&tp_work);
}

static void tp_handle_read_error(int error)
{
    /* Transient NACK/EIO must not immediately turn a drag into a release.
     * Delayable work yields the system queue; timeouts are not retried here. */
    if (error == -EIO && tp_retry_attempt < BL6178_READ_RETRIES) {
        ++tp_retry_attempt;
        LOG_WRN("Touch EIO retry %u/%u scheduled in 10ms",
                tp_retry_attempt, BL6178_READ_RETRIES);
        k_work_reschedule(&tp_retry_work, K_MSEC(10));
        return;
    }
    (void)k_work_cancel_delayable(&tp_retry_work);
    tp_cancel_touch();
}

static void tp_read_work_handler(struct k_work *work)
{
    static bool first_read_logged;
    static uint8_t invalid_frames_logged;
    uint8_t buf[BL6178_READ_LEN];
    int ret;

#if defined(CONFIG_APP_TOUCH_POLL_TEST) && CONFIG_APP_TOUCH_POLL_TEST
    ++tp_diag.reads;
#endif

    /* Match liot_tpDev_BL6178.c: write 01 01 before reading the frame. */
    ret = i2c_reg_write_byte(i2c_dev, BL6178_I2C_ADDR,
                             BL6178_REG_TD_STATUS, BL6178_REG_TD_STATUS);
#if defined(CONFIG_APP_TOUCH_POLL_TEST) && CONFIG_APP_TOUCH_POLL_TEST
    tp_diag.last_ret = ret;
    if (ret < 0) {
        ++tp_diag.errors;
    }
#endif
    if (ret < 0) {
        LOG_WRN("Touch frame command write (01 01) failed: %d", ret);
        tp_handle_read_error(ret);
        return;
    }
    ret = i2c_burst_read(i2c_dev, BL6178_I2C_ADDR,
                         BL6178_REG_TD_STATUS, buf, sizeof(buf));
#if defined(CONFIG_APP_TOUCH_POLL_TEST) && CONFIG_APP_TOUCH_POLL_TEST
    tp_diag.last_ret = ret;
    if (ret < 0) {
        ++tp_diag.errors;
    } else {
        memcpy(tp_diag.frame, buf, sizeof(buf));
        tp_diag.has_frame = true;
    }
#endif
    if (ret < 0) {
        LOG_WRN("I2C read failed: %d", ret);
        tp_handle_read_error(ret);
        return;
    }
    if (tp_retry_attempt > 0) {
        LOG_INF("Touch I2C recovered");
        tp_retry_attempt = 0;
        (void)k_work_cancel_delayable(&tp_retry_work);
    }
    if (!first_read_logged) {
        LOG_HEXDUMP_INF(buf, sizeof(buf), "First BL6178 touch frame (reg 0x01)");
        first_read_logged = true;
    }

    struct tp_data td = {0};
    td.touch_cnt = buf[0] & 0x0F;
    uint8_t event = (buf[2] >> 6) & 0x03;

    if (td.touch_cnt == 0) {
#if defined(CONFIG_APP_TOUCH_POLL_TEST) && CONFIG_APP_TOUCH_POLL_TEST
        ++tp_diag.releases;
#endif
        atomic_set(&release_pending, 1);
        return;
    }

    /* This panel supports one point; 0xFF is not a fifteen-point press. */
    if (td.touch_cnt != 1) {
        goto invalid_frame;
    }
    /* Reference maps event 3 to NONE; UP/NONE may have placeholder coords. */
    if (event == 1 || event == 3) {
#if defined(CONFIG_APP_TOUCH_POLL_TEST) && CONFIG_APP_TOUCH_POLL_TEST
        ++tp_diag.releases;
#endif
        atomic_set(&release_pending, 1);
        return;
    }

    /* Parse first touch point (offset 2 = after TD_STATUS + gesture) */
    td.x = ((buf[2] & 0x3F) << 8) | buf[3];
    td.y = ((buf[4] & 0x0F) << 8) | buf[5];
    if (td.x >= DISP_HOR_RES || td.y >= DISP_VER_RES) {
        goto invalid_frame;
    }
#if defined(CONFIG_APP_TOUCH_POLL_TEST) && CONFIG_APP_TOUCH_POLL_TEST
    ++tp_diag.valid;
#endif
    LOG_DBG("Touch: count=%u x=%u y=%u", td.touch_cnt, td.x, td.y);

    atomic_clear(&release_pending);

    /* Drain stale data, keep only latest */
    struct tp_data stale;
    while (k_msgq_get(&touch_msgq, &stale, K_NO_WAIT) == 0) {}
    k_msgq_put(&touch_msgq, &td, K_NO_WAIT);
    return;

invalid_frame:
#if defined(CONFIG_APP_TOUCH_POLL_TEST) && CONFIG_APP_TOUCH_POLL_TEST
    ++tp_diag.invalid;
#endif
    /* Bound diagnostics instead of flooding the console/LVGL with bad frames. */
    if (invalid_frames_logged < 3) {
        LOG_WRN("Reject touch frame: count=%u event=%u, panel=%ux%u",
                td.touch_cnt, event, DISP_HOR_RES, DISP_VER_RES);
        LOG_HEXDUMP_WRN(buf, sizeof(buf), "Invalid BL6178 touch frame");
        ++invalid_frames_logged;
    }
    tp_cancel_touch();
}

static void tp_int_handler(const struct device *dev,
                           struct gpio_callback *cb, uint32_t pins)
{
#if defined(CONFIG_APP_TOUCH_POLL_TEST) && CONFIG_APP_TOUCH_POLL_TEST
    atomic_inc(&tp_irq_count);
#endif
    k_work_submit(&tp_work);
}

#if defined(CONFIG_APP_TOUCH_POLL_TEST) && CONFIG_APP_TOUCH_POLL_TEST
static void tp_poll_handler(struct k_work *work)
{
    static int64_t next_report_ms;

    /* Same queue as IRQ reads: never issue concurrent I2C frame transactions. */
    tp_read_work_handler(&tp_work);
    int64_t now = k_uptime_get();

    if (now >= next_report_ms) {
        LOG_INF("Touch diag: INT=%d irq=%ld reads=%u errors=%u invalid=%u valid=%u releases=%u ret=%d",
                gpio_pin_get(tp_int_port, TP_INT_PIN),
                (long)atomic_get(&tp_irq_count), tp_diag.reads,
                tp_diag.errors, tp_diag.invalid, tp_diag.valid,
                tp_diag.releases, tp_diag.last_ret);
        if (tp_diag.has_frame) {
            LOG_HEXDUMP_INF(tp_diag.frame, sizeof(tp_diag.frame),
                            "Latest successful touch read");
        }
        next_report_ms = now + 2000;
    }
    k_work_schedule(&tp_poll_work, K_MSEC(50));
}
#endif

/* Log the actual LVGL input state; keep reporting across successive touches. */
static void bl6178_log_input(const lv_indev_data_t *data)
{
    static bool pressed;
    static lv_coord_t logged_x, logged_y;
    static int64_t last_move_ms;

    input_status.point = data->point;
    input_status.pressed = data->state == LV_INDEV_STATE_PR;

    if (data->state == LV_INDEV_STATE_PR) {
        int64_t now = k_uptime_get();

        if (!pressed) {
            LOG_INF("Touch DOWN: x=%d y=%d", data->point.x, data->point.y);
            pressed = true;
            ++input_status.presses;
            logged_x = data->point.x;
            logged_y = data->point.y;
            last_move_ms = now;
        } else if ((data->point.x != logged_x || data->point.y != logged_y) &&
                   now - last_move_ms >= 100) {
            /* At most ten MOVE logs/s; a stationary press stays quiet. */
            LOG_INF("Touch MOVE: x=%d y=%d", data->point.x, data->point.y);
            logged_x = data->point.x;
            logged_y = data->point.y;
            last_move_ms = now;
        }
    } else if (pressed) {
        LOG_INF("Touch UP: x=%d y=%d", data->point.x, data->point.y);
        pressed = false;
        ++input_status.releases;
    }
}

/* Deferred-release touch read callback for LVGL */
static void bl6178_read_cb(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    static lv_coord_t last_x, last_y;
    static lv_indev_state_t last_state = LV_INDEV_STATE_REL;
    static bool deferred_release;

    if (deferred_release) {
        deferred_release = false;
        last_state = LV_INDEV_STATE_REL;
        data->state = last_state;
        data->point.x = last_x;
        data->point.y = last_y;
        bl6178_log_input(data);
        return;
    }

    if (atomic_set(&release_pending, 0)) {
        struct tp_data td;
        bool got_final = false;
        while (k_msgq_get(&touch_msgq, &td, K_NO_WAIT) == 0) {
            if (td.touch_cnt > 0) {
                last_x = td.x;
                last_y = td.y;
                got_final = true;
            }
        }
        if (got_final) {
            last_state = LV_INDEV_STATE_PR;
            deferred_release = true;
        } else {
            last_state = LV_INDEV_STATE_REL;
        }
    } else {
        struct tp_data td;
        if (k_msgq_get(&touch_msgq, &td, K_NO_WAIT) == 0) {
            if (td.touch_cnt > 0) {
                last_x = td.x;
                last_y = td.y;
                last_state = LV_INDEV_STATE_PR;
            } else {
                last_state = LV_INDEV_STATE_REL;
            }
        }
    }

    data->state = last_state;
    data->point.x = last_x;
    data->point.y = last_y;
    bl6178_log_input(data);
}

static lv_indev_drv_t indev_drv;

int bl6178_init(void)
{
    if (!device_is_ready(i2c_dev)) {
        LOG_ERR("I2C22 device not ready");
        return -ENODEV;
    }
    if (!gpio_is_ready_dt(&tp_rst) || !device_is_ready(tp_int_port)) {
        LOG_ERR("Touch GPIO device not ready");
        return -ENODEV;
    }

    LOG_INF("BL6178 init: addr=0x%02X, I2C=%u Hz, SDA=P1.14 SCL=P1.15",
            BL6178_I2C_ADDR, DT_PROP(DT_NODELABEL(i2c22), clock_frequency));

    /* Hardware reset: active-low GPIO, physically high -> low -> high. */
    int ret = gpio_pin_configure_dt(&tp_rst, GPIO_OUTPUT_INACTIVE);
    if (ret < 0) {
        LOG_ERR("Touch reset configuration failed: %d", ret);
        return ret;
    }
    k_msleep(20);
    ret = gpio_pin_set_dt(&tp_rst, 1);
    if (ret < 0) {
        LOG_ERR("Touch reset assert failed: %d", ret);
        return ret;
    }
    k_msleep(20);
    ret = gpio_pin_set_dt(&tp_rst, 0);
    if (ret < 0) {
        LOG_ERR("Touch reset release failed: %d", ret);
        return ret;
    }
    k_msleep(BL6178_RESET_READY_MS);

    /* Verify chip ID */
    uint8_t chip_id = 0;
    for (int attempt = 1; attempt <= BL6178_ID_READ_ATTEMPTS; ++attempt) {
        ret = bl6178_read_chip_id(&chip_id);
        if (ret == 0) {
            break;
        }
        LOG_WRN("BL6178 ID read attempt %d/%d failed: %d",
                attempt, BL6178_ID_READ_ATTEMPTS, ret);
        if (attempt < BL6178_ID_READ_ATTEMPTS) {
            k_msleep(50);
        }
    }
    if (ret < 0) {
        LOG_ERR("BL6178 I2C probe failed: %d; check power, RST, SDA/SCL and pull-ups",
                ret);
        /* Do not register an LVGL input device for an unreachable controller. */
        return ret;
    }
    LOG_INF("BL6178 chip_id=0x%02X (expected 0x%02X)",
            chip_id, BL6178_CHIP_ID_VAL);
    if (chip_id != BL6178_CHIP_ID_VAL) {
        /* Keep communicating so the existing vendor-derived map can be checked. */
        LOG_WRN("Unexpected chip ID after reference command sequence (expected 0x23)");
    }

    /* Init work item for deferred I2C reads */
    k_work_init(&tp_work, tp_read_work_handler);
    k_work_init_delayable(&tp_retry_work, tp_retry_handler);

    /* Configure interrupt pin: P1.10, falling edge, pull-up */
    ret = gpio_pin_configure(tp_int_port, TP_INT_PIN,
                             GPIO_INPUT | GPIO_PULL_UP);
    if (ret < 0) {
        LOG_ERR("Touch INT configuration failed: %d", ret);
        return ret;
    }
    gpio_init_callback(&tp_int_cb_data, tp_int_handler,
                       BIT(TP_INT_PIN));
    ret = gpio_add_callback(tp_int_port, &tp_int_cb_data);
    if (ret < 0) {
        LOG_ERR("Touch INT callback registration failed: %d", ret);
        return ret;
    }
    /* Raw GPIO has no active-low DT flag: request a physical falling edge. */
    ret = gpio_pin_interrupt_configure(tp_int_port, TP_INT_PIN,
                                       GPIO_INT_EDGE_FALLING);
    if (ret < 0) {
        (void)gpio_remove_callback(tp_int_port, &tp_int_cb_data);
        LOG_ERR("Touch INT enable failed: %d", ret);
        return ret;
    }

    /* Read once even if INT was already low when edge detection was enabled. */
    k_work_submit(&tp_work);

#if defined(CONFIG_APP_TOUCH_POLL_TEST) && CONFIG_APP_TOUCH_POLL_TEST
    k_work_init_delayable(&tp_poll_work, tp_poll_handler);
    k_work_schedule(&tp_poll_work, K_MSEC(50));
    LOG_INF("Touch polling diagnostic enabled: 50ms reads, 2s reports");
#endif

    LOG_INF("BL6178 touch initialized (I2C addr 0x%02X)", BL6178_I2C_ADDR);
    return 0;
}

void bl6178_lvgl_register(void)
{
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = bl6178_read_cb;
    indev_drv.long_press_time = 600;
    indev_drv.gesture_limit = 40;
    indev_drv.gesture_min_velocity = 1;
    lv_indev_drv_register(&indev_drv);

    LOG_INF("LVGL touch input device registered");
}
