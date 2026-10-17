#include <zephyr/logging/log.h>
#include "sdk_lvgl.h"
#include "bl6178.h"
#include "lvgl.h"

LOG_MODULE_REGISTER(sdk_lvgl_touch, LOG_LEVEL_INF);
static lv_indev_drv_t indev_drv;

static void read_cb(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    (void)drv;
    struct bl6178_sample sample;
    bl6178_read_input(&sample);
    data->point.x = sample.point.x;
    data->point.y = sample.point.y;
    data->state = sample.pressed ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
}

void bl6178_lvgl_register(void)
{
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = read_cb;
    indev_drv.long_press_time = 600;
    indev_drv.gesture_limit = 40;
    indev_drv.gesture_min_velocity = 1;
    lv_indev_drv_register(&indev_drv);
    LOG_INF("LVGL touch input device registered");
}
