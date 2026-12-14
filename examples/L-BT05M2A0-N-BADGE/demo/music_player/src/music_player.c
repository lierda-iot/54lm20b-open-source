#include "user_main.h"
#include "music_player_ui.h"
#include "music_player_display.h"
#include "music_player_service.h"
#include "bl6178.h"
#include <string.h>
#include "lcd_board.h"
#include "liot_log.h"

#include <errno.h>
#include <zephyr/kernel.h>

BUILD_ASSERT(DISP_HOR_RES == 360 && DISP_VER_RES == 360, "Music player layout requires 360x360");

static void touch_read(lv_indev_drv_t *driver, lv_indev_data_t *data)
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
    (void)lcd_board_log_init();
    LIOT_LOG_INF("music_player", "Flash streaming MP3 player, 8kHz mono / ES8375");
    lv_init();
    int ret = board_lcd_init();

    if (ret != 0)
    {
        LIOT_LOG_ERR("music_player", "LCD init failed: %d", ret);
        return ret;
    }
    music_player_display_register();
    if (lv_disp_get_default() == NULL)
    {
        return -ENODEV;
    }
    lv_scr_load(music_player_ui_create());
    lv_refr_now(NULL);
    static lv_indev_drv_t input;
    ret = bl6178_init();
    if (!ret) {
        lv_indev_drv_init(&input);
        input.type = LV_INDEV_TYPE_POINTER;
        input.read_cb = touch_read;
        if (!lv_indev_drv_register(&input)) ret = -ENOMEM;
    }
    if (ret) LIOT_LOG_ERR("music_player", "Touch init failed: %d", ret);
    music_player_service_init();
    struct music_player_state previous = {0};
    bool have_state = false;
    uint32_t updated = 0;
    for (;;)
    {
        uint32_t now = k_uptime_get_32();
        if ((uint32_t)(now-updated) >= 100 || !have_state) {
            struct music_player_state current;
            music_player_service_snapshot(&current);
            if (!have_state || memcmp(&previous,&current,sizeof(current))) {
                music_player_ui_update(&current);
                previous = current;
                have_state = true;
            }
            updated = now;
        }
        lv_timer_handler();
        k_msleep(5);
    }
}
