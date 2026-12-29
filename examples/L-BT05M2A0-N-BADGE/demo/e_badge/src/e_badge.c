#include "user_main.h"
#include "e_badge_ui.h"
#include "cat1/cat1.h"
#include "e_badge_power.h"
#include "battery/e_badge_battery.h"
#include "e_badge_recorder.h"
#include "e_badge_music.h"
#include "e_badge_audio.h"
#include "e_badge_album.h"
#include "e_badge_gsensor.h"
#include "e_badge_gnss.h"
#include "e_badge_album_service.h"
#include "e_badge_display.h"
#include "bl6178.h"
#include "lcd_board.h"
#include "liot_log.h"
#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/kernel.h>

BUILD_ASSERT(DISP_HOR_RES == 360 && DISP_VER_RES == 360, "BADGE menu requires 360x360");

static void e_badge_touch_read(lv_indev_drv_t *driver, lv_indev_data_t *data)
{
    struct bl6178_sample sample;
    ARG_UNUSED(driver);
    bl6178_read_input(&sample);
    data->point.x = sample.point.x;
    data->point.y = sample.point.y;
    data->state = sample.pressed ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
}

int user_main(void)
{
    int ret = e_badge_power_wait();
    if (ret)
    {
        printk("[e_badge] Power key initialization failed: %d\n", ret);
        return ret;
    }
    (void)lcd_board_log_init();
    if (!device_is_ready(DEVICE_DT_GET(DT_NODELABEL(badge_gnss_backup))))
        LIOT_LOG_ERR("e_badge", "GNSS backup LDO1 initialization failed");
    LIOT_LOG_INF("e_badge", "9-item v3 badge menu, initial_theme=%s",
                 IS_ENABLED(CONFIG_E_BADGE_NIGHT_THEME) ? "night" : "day");
    lv_init();
    ret = board_lcd_init();
    if (ret)
    {
        LIOT_LOG_ERR("e_badge", "LCD init failed: %d", ret);
        return ret;
    }
    e_badge_display_register();
    if (!lv_disp_get_default())
        return -ENODEV;
    e_badge_ui_boot();
    lv_obj_t *screen = e_badge_ui_create(bl6178_get_fault_count);
    if (!screen)
    {
        LIOT_LOG_ERR("e_badge", "Image decoder registration failed");
        return -ENOMEM;
    }
    cat1_start();
    struct e_badge_battery_view battery;
    if (e_badge_battery_next(&battery)) e_badge_ui_battery(&battery);
    lv_scr_load(screen);
    lv_refr_now(NULL);

    static lv_indev_drv_t input;
    ret = bl6178_init();
    if (!ret)
    {
        lv_indev_drv_init(&input);
        input.type = LV_INDEV_TYPE_POINTER;
        input.read_cb = e_badge_touch_read;
        if (!lv_indev_drv_register(&input))
            ret = -ENOMEM;
    }
    if (ret)
        LIOT_LOG_ERR("e_badge", "Touch init failed: %d", ret);
    ret = e_badge_recorder_init();
    if (ret)
        LIOT_LOG_ERR("e_badge", "Recorder service init failed: %d", ret);
    e_badge_album_service_init();
    e_badge_music_init();
    for (;;)
    {
        e_badge_ui_signal(cat1_signal_get());
        if (e_badge_battery_next(&battery)) e_badge_ui_battery(&battery);
        e_badge_audio_poll();
        e_badge_music_poll(k_uptime_get_32());
        e_badge_recorder_poll(k_uptime_get_32());
        e_badge_album_poll(k_uptime_get_32());
        e_badge_gsensor_poll(k_uptime_get_32());
        e_badge_gnss_poll(k_uptime_get_32());
        e_badge_ui_friend_poll(k_uptime_get_32());
        lv_timer_handler();
        e_badge_album_render_done();
        if (e_badge_power_shutdown_requested())
        {
            e_badge_power_shutdown();
        }
        k_msleep(5);
    }
}
