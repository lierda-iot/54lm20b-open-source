#include "bl6178.h"

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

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

static volatile bool release_pending;
static struct k_work tp_work;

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
#define BL6178_REG_CHIP_ID       0xB8
#define BL6178_CHIP_ID_VAL       0x23
#define BL6178_TOUCH_HEAD_LEN    2
#define BL6178_POINT_DATA_LEN    6
#define BL6178_READ_LEN          (BL6178_TOUCH_HEAD_LEN + BL6178_POINT_DATA_LEN)

static void tp_read_work_handler(struct k_work *work)
{
    uint8_t buf[BL6178_READ_LEN];
    int ret;

    ret = i2c_burst_read(i2c_dev, BL6178_I2C_ADDR,
                         BL6178_REG_TD_STATUS, buf, sizeof(buf));
    if (ret < 0) {
        LOG_WRN("I2C read failed: %d", ret);
        return;
    }

    struct tp_data td;
    td.touch_cnt = buf[0] & 0x0F;

    if (td.touch_cnt == 0) {
        release_pending = true;
        return;
    }

    /* Parse first touch point (offset 2 = after TD_STATUS + gesture) */
    td.x = ((buf[2] & 0x3F) << 8) | buf[3];
    td.y = ((buf[4] & 0x0F) << 8) | buf[5];

    release_pending = false;

    /* Drain stale data, keep only latest */
    struct tp_data stale;
    while (k_msgq_get(&touch_msgq, &stale, K_NO_WAIT) == 0) {}
    k_msgq_put(&touch_msgq, &td, K_NO_WAIT);
}

static void tp_int_handler(const struct device *dev,
                           struct gpio_callback *cb, uint32_t pins)
{
    k_work_submit(&tp_work);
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
        return;
    }

    if (release_pending) {
        struct tp_data td;
        bool got_final = false;
        while (k_msgq_get(&touch_msgq, &td, K_NO_WAIT) == 0) {
            if (td.touch_cnt > 0) {
                last_x = td.x;
                last_y = td.y;
                got_final = true;
            }
        }
        release_pending = false;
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
}

static lv_indev_drv_t indev_drv;

int bl6178_init(void)
{
    /* Hardware reset (high → low → high, per BL6178 driver) */
    gpio_pin_configure_dt(&tp_rst, GPIO_OUTPUT_INACTIVE);
    k_msleep(20);
    gpio_pin_set_dt(&tp_rst, 1); /* assert reset (active low → drive low) */
    k_msleep(20);
    gpio_pin_set_dt(&tp_rst, 0); /* de-assert reset */
    k_msleep(20);

    if (!device_is_ready(i2c_dev)) {
        LOG_ERR("I2C22 device not ready");
        return -ENODEV;
    }

    /* Verify chip ID */
    uint8_t chip_id = 0;
    int ret = i2c_reg_read_byte(i2c_dev, BL6178_I2C_ADDR,
                                BL6178_REG_CHIP_ID, &chip_id);
    if (ret == 0) {
        LOG_INF("BL6178 chip_id=0x%02X (expected 0x%02X)",
                chip_id, BL6178_CHIP_ID_VAL);
    } else {
        LOG_WRN("BL6178 chip ID read failed: %d", ret);
    }

    /* Init work item for deferred I2C reads */
    k_work_init(&tp_work, tp_read_work_handler);

    /* Configure interrupt pin: P1.10, falling edge, pull-up */
    gpio_pin_configure(tp_int_port, TP_INT_PIN,
                       GPIO_INPUT | GPIO_PULL_UP);
    gpio_pin_interrupt_configure(tp_int_port, TP_INT_PIN,
                                GPIO_INT_EDGE_TO_ACTIVE);
    gpio_init_callback(&tp_int_cb_data, tp_int_handler,
                       BIT(TP_INT_PIN));
    gpio_add_callback(tp_int_port, &tp_int_cb_data);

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