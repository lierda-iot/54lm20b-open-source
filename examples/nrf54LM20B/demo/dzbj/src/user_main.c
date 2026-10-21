#include <zephyr/kernel.h>
#include <errno.h>
#include "user_main.h"
#include "lcd_board.h"
#include "bl6178.h"
#include "sdk_lvgl.h"
#include "lvgl.h"
#if defined(CONFIG_APP_LVGL_TRIAL) && CONFIG_APP_LVGL_TRIAL
#include "trial_ui.h"
#else
#include "gui_guider.h"
#endif

#if !defined(CONFIG_APP_LVGL_TRIAL) || !CONFIG_APP_LVGL_TRIAL
lv_ui guider_ui;
#endif

int user_main(void)
{
    printk("demo_dzbj: starting LVGL...\n");

    lv_init();

    int ret = board_lcd_init();
    if (ret < 0) {
        printk("LCD init failed: %d\n", ret);
        return ret;
    }
#if defined(CONFIG_APP_LCD_COLOR_TEST) && CONFIG_APP_LCD_COLOR_TEST
    static const uint16_t test_colors[] = {0xF800, 0x07E0, 0x001F};
    for (size_t i = 0; i < ARRAY_SIZE(test_colors); ++i) {
        ret = liot_lcd_clear_screen(board_lcd, test_colors[i]);
        if (ret < 0) {
            printk("LCD color fill failed: %d\n", ret);
            return ret;
        }
        printk("LCD color fill sent: 0x%04x\n", test_colors[i]);
        k_msleep(1000);
    }
#endif
    sdk_lvgl_display_register();

#if defined(CONFIG_APP_LVGL_TRIAL) && CONFIG_APP_LVGL_TRIAL
    if (CONFIG_APP_BOOT_SPLASH_MS > 0) {
        trial_ui_show_boot_image();
    }
    int64_t splash_started = k_uptime_get();
#endif

#if defined(CONFIG_APP_IMAGE_MENU_AUTOPLAY) && CONFIG_APP_IMAGE_MENU_AUTOPLAY
    /* Run the display demo independently of the touch hardware under repair. */
    ret = -ENODEV;
    printk("Image menu autoplay: touch input disabled\n");
#else
    ret = bl6178_init();
    if (ret < 0) {
        printk("BL6178 init failed: %d\n", ret);
    } else {
        bl6178_lvgl_register();
    }
#endif

#if defined(CONFIG_APP_LVGL_TRIAL) && CONFIG_APP_LVGL_TRIAL
    while (k_uptime_get() - splash_started < CONFIG_APP_BOOT_SPLASH_MS) {
        lv_task_handler();
        k_msleep(5);
    }
    trial_ui_init(ret == 0);
#else
    setup_ui(&guider_ui);
#endif

    while (1) {
        static int64_t last_slow_report;
        int64_t handler_start = k_uptime_get();
        lv_task_handler();
        int64_t handler_end = k_uptime_get();
        if (handler_end - handler_start >= 100 && handler_end - last_slow_report >= 2000) {
            printk("LVGL handler slow: %lld ms\n", (long long)(handler_end - handler_start));
            last_slow_report = handler_end;
        }
        k_msleep(5);
    }
    return 0;
}
