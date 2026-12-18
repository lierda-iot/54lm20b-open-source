#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include "sdk_lvgl.h"
#include "lcd_board.h"
#include "lvgl.h"

LOG_MODULE_REGISTER(sdk_lvgl_display, LOG_LEVEL_INF);
BUILD_ASSERT(LV_COLOR_DEPTH == 16, "LCD port requires RGB565");
BUILD_ASSERT(sizeof(lv_color_t) == sizeof(uint16_t), "Unexpected LVGL pixel size");
static lv_disp_draw_buf_t draw_buf;
static lv_disp_drv_t disp_drv;
static lv_color_t buf0[DISP_BUF_SIZE] __aligned(4);

/* LVGL flush callback */
static void lcd_flush_cb(lv_disp_drv_t *drv,
                            const lv_area_t *area,
                            lv_color_t *color_p)
{
    static bool first_flush_logged;
    static uint32_t frame_bytes, frame_flushes, frame_write_ms;
    static int64_t frame_start_ms, last_report_ms;
    int64_t start = k_uptime_get();
    if (frame_flushes == 0) {
        frame_start_ms = start;
    }
    const liot_lcd_area_t region = {area->x1, area->y1, area->x2, area->y2};
    int ret = liot_lcd_write_area(board_lcd, &region, (const uint16_t *)color_p, 0,
                               LV_COLOR_16_SWAP != 0);
    int64_t end = k_uptime_get();
    ++frame_flushes;
    frame_write_ms += end - start;
    frame_bytes += ((uint32_t)area->x2 - area->x1 + 1U) *
                   ((uint32_t)area->y2 - area->y1 + 1U) * 2U;

    if (ret < 0) {
        LOG_ERR("Display flush failed: (%d,%d)-(%d,%d), error %d",
                area->x1, area->y1, area->x2, area->y2, ret);
    } else if (!first_flush_logged) {
        LOG_INF("First display flush: (%d,%d)-(%d,%d)",
                area->x1, area->y1, area->x2, area->y2);
        first_flush_logged = true;
    }
    if (lv_disp_flush_is_last(drv)) {
        /* Span starts at the first flush; it excludes that chunk's rendering. */
        if (end - frame_start_ms >= 100 && end - last_report_ms >= 2000) {
            LOG_INF("Display refresh slow: span=%lld ms write=%u ms bytes=%u flushes=%u",
                    (long long)(end - frame_start_ms), frame_write_ms,
                    frame_bytes, frame_flushes);
            last_report_ms = end;
        }
        frame_bytes = frame_flushes = frame_write_ms = 0;
    }
    /* Always release LVGL's buffer, including failed synchronous transfers. */
    lv_disp_flush_ready(drv);
}

void sdk_lvgl_display_register(void)
{
    lv_disp_draw_buf_init(&draw_buf, buf0, NULL, DISP_BUF_SIZE);

    lv_disp_drv_init(&disp_drv);
    const liot_lcd_Device_info_t *info = liot_lcd_get_info(board_lcd);
    if (!info) { LOG_ERR("LCD is not initialized"); return; }
    disp_drv.hor_res     = info->width;
    disp_drv.ver_res     = info->height;
    disp_drv.flush_cb    = lcd_flush_cb;
    disp_drv.draw_buf    = &draw_buf;
    disp_drv.full_refresh = 0;
    disp_drv.direct_mode = 0;
    lv_disp_drv_register(&disp_drv);

    LOG_INF("LVGL display driver registered (%dx%d)", DISP_HOR_RES, DISP_VER_RES);
}
