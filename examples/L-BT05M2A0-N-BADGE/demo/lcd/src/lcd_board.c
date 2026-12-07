#include "lcd_board.h"
#include "board_power.h"
#include "liot_log.h"
#include <zephyr/kernel.h>
#include <errno.h>

LIOT_ADD_DISPLAY(liot_gc9b72_dev);
liot_lcd_handle_t board_lcd;

int lcd_board_log_init(void)
{
    const liot_log_config_t config = {.level = LIOT_LOG_INFO};
    int ret = liot_log_init(&config);
    if (ret && ret != -EALREADY)
    {
        /* Deferred printk also reaches the retained RTT backend. */
        printk("[lcd_board] USB LOG init failed: %d; LCD will continue, check RTT\n", ret);
        return ret;
    }
    LIOT_LOG_INF("lcd_board", "USB CDC ACM initialized; open CON1 COM port with DTR=1");
    return 0;
}

uint32_t board_lcd_requested_frequency(void)
{
#ifdef CONFIG_OPENSDK_LCD_FREQ_HZ
    return CONFIG_OPENSDK_LCD_FREQ_HZ;
#else
    return 32000000U;
#endif
}

int board_lcd_init(void)
{
    if (board_lcd)
    {
        LIOT_LOG_DBG("lcd_board", "LCD already initialized");
        return 0;
    }
    int64_t start_ms = k_uptime_get();
    LIOT_LOG_INF("lcd_board", "LCD init begin: GC9B72 profile, %ux%u RGB565, QSPI=%u Hz",
                 DISP_HOR_RES, DISP_VER_RES, board_lcd_requested_frequency());
    int ret = board_lcd_power_init();
    if (ret < 0)
    {
        LIOT_LOG_ERR("lcd_board", "LCD supply preparation failed: %d", ret);
        return ret;
    }
    const liot_lcd_config_t cfg = {
        .lcdDev = &liot_gc9b72_dev,
        .interface =
            {
                .type = LIOT_LCD_INTERFACE_QSPI,
                .qspi = {.speed = board_lcd_requested_frequency(),
                         .command_speed = 8000000U,
                         .sync = true},
                .blk = {.type = LIOT_LCD_BACKLIGHT_PWM, .initial_level = 0},
                .rst = {.assert_ms = 100, .release_ms = 120},
            },
    };
    LIOT_LOG_INF("lcd_board", "panel init: cmd=%u Hz, reset=%u/%u ms",
                 cfg.interface.qspi.command_speed, cfg.interface.rst.assert_ms,
                 cfg.interface.rst.release_ms);
    ret = liot_lcd_init_ex(&cfg, &board_lcd);
    if (ret < 0)
    {
        LIOT_LOG_ERR("lcd_board", "panel reset/command initialization failed: %d", ret);
        return ret;
    }
    const liot_lcd_Device_info_t *info = liot_lcd_get_info(board_lcd);
    if (!info || info->width != DISP_HOR_RES || info->height != DISP_VER_RES)
    {
        LIOT_LOG_ERR("lcd_board", "panel geometry mismatch: actual=%ux%u expected=%ux%u",
                     info ? info->width : 0, info ? info->height : 0, DISP_HOR_RES, DISP_VER_RES);
        (void)liot_lcd_close(board_lcd);
        board_lcd = NULL;
        return -EINVAL;
    }
    ret = liot_lcd_clear_screen(board_lcd, 0x0000);
    if (ret < 0)
    {
        LIOT_LOG_ERR("lcd_board", "initial black frame failed: %d", ret);
    }
    else
    {
        LIOT_LOG_INF("lcd_board", "initial black frame submitted");
        ret = liot_lcd_set_brightness(board_lcd, CONFIG_BADGE_LCD_BRIGHTNESS);
        if (ret < 0)
        {
            LIOT_LOG_ERR("lcd_board", "backlight setup failed: level=%u%% error=%d",
                         CONFIG_BADGE_LCD_BRIGHTNESS, ret);
        }
    }
    if (ret < 0)
    {
        (void)liot_lcd_close(board_lcd);
        board_lcd = NULL;
    }
    else
    {
        LIOT_LOG_INF("lcd_board", "LCD ready: brightness=%u%% init=%lld ms",
                     liot_lcd_get_brightness(board_lcd), (long long)(k_uptime_get() - start_ms));
    }
    return ret;
}
