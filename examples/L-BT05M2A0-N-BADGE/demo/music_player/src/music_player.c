#include "user_main.h"
#include "music_player_ui.h"
#include "music_player_display.h"
#include "lcd_board.h"
#include "liot_log.h"

#include <errno.h>
#include <zephyr/kernel.h>

BUILD_ASSERT(DISP_HOR_RES == 360 && DISP_VER_RES == 360, "Music player layout requires 360x360");

int user_main(void)
{
    (void)lcd_board_log_init();
    LIOT_LOG_INF("music_player", "Static 360x360 music player layout");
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
    for (;;)
    {
        lv_timer_handler();
        k_msleep(5);
    }
}
