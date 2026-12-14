#include "e_badge_display.h"
#include "lcd_board.h"
#include "lvgl.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(e_badge_display, LOG_LEVEL_INF);
BUILD_ASSERT(LV_COLOR_DEPTH == 16, "LCD port requires RGB565");
BUILD_ASSERT(sizeof(lv_color_t) == sizeof(uint16_t), "Unexpected LVGL pixel size");
static lv_disp_draw_buf_t e_badge_draw_buffer;
static lv_disp_drv_t e_badge_display_driver;
static lv_color_t e_badge_pixels[DISP_BUF_SIZE] __aligned(4);

static void e_badge_display_flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels)
{
    const liot_lcd_area_t region = {area->x1, area->y1, area->x2, area->y2};
    int ret = liot_lcd_write_area(board_lcd, &region, (const uint16_t *)pixels, 0, LV_COLOR_16_SWAP != 0);

    if (ret != 0)
    {
        LOG_ERR("Display flush failed: (%d,%d)-(%d,%d), error %d",
            area->x1, area->y1, area->x2, area->y2, ret);
    }
    lv_disp_flush_ready(driver);
}

void e_badge_display_register(void)
{
    const liot_lcd_Device_info_t *info = liot_lcd_get_info(board_lcd);

    if (info == NULL)
    {
        LOG_ERR("LCD is not initialized");
        return;
    }
    lv_disp_draw_buf_init(&e_badge_draw_buffer, e_badge_pixels, NULL, DISP_BUF_SIZE);
    lv_disp_drv_init(&e_badge_display_driver);
    e_badge_display_driver.hor_res = info->width;
    e_badge_display_driver.ver_res = info->height;
    e_badge_display_driver.flush_cb = e_badge_display_flush;
    e_badge_display_driver.draw_buf = &e_badge_draw_buffer;
    lv_disp_drv_register(&e_badge_display_driver);
}
