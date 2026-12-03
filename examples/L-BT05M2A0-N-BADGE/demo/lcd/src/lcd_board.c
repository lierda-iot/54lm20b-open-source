#include "lcd_board.h"
#include "board_power.h"
#include <errno.h>

LIOT_ADD_DISPLAY(liot_gc9b72_dev);
liot_lcd_handle_t board_lcd;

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
    if (board_lcd) { return 0; }
    int ret = board_lcd_power_init();
    if (ret < 0) { return ret; }
    const liot_lcd_config_t cfg = {
        .lcdDev = &liot_gc9b72_dev,
        .interface = {
            .type = LIOT_LCD_INTERFACE_QSPI,
            .qspi = {.speed = board_lcd_requested_frequency(),
                     .command_speed = 8000000U, .sync = true},
            .blk = {.type = LIOT_LCD_BACKLIGHT_PWM, .initial_level = 0},
            .rst = {.assert_ms = 100, .release_ms = 120},
        },
    };
    ret = liot_lcd_init_ex(&cfg, &board_lcd);
    if (ret < 0) { return ret; }
    const liot_lcd_Device_info_t *info = liot_lcd_get_info(board_lcd);
    if (!info || info->width != DISP_HOR_RES || info->height != DISP_VER_RES) {
        (void)liot_lcd_close(board_lcd);
        board_lcd = NULL;
        return -EINVAL;
    }
    ret = liot_lcd_clear_screen(board_lcd, 0x0000);
    if (ret == 0) {
        ret = liot_lcd_set_brightness(board_lcd, CONFIG_BADGE_LCD_BRIGHTNESS);
    }
    if (ret < 0) {
        (void)liot_lcd_close(board_lcd);
        board_lcd = NULL;
    }
    return ret;
}
