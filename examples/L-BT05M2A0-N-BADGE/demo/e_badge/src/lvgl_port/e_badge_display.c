#include "e_badge_display.h"
#include "lcd_board.h"
#include "lvgl.h"
#include "audio_recorder_state.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(e_badge_display, LOG_LEVEL_INF);
BUILD_ASSERT(LV_COLOR_DEPTH == 16, "LCD port requires RGB565");
BUILD_ASSERT(sizeof(lv_color_t) == sizeof(uint16_t), "Unexpected LVGL pixel size");
static lv_disp_draw_buf_t e_badge_draw_buffer;
static lv_disp_drv_t e_badge_display_driver;
/* A moving menu tile fits in one LVGL render pass before synchronous flush.
 * Keep this application-local; other examples retain the shared 40-line size. */
#define E_BADGE_DRAW_LINES 240U
#define E_BADGE_DRAW_PIXELS (DISP_HOR_RES * E_BADGE_DRAW_LINES)
static union
{
    lv_color_t menu[E_BADGE_DRAW_PIXELS];
    uint8_t pcm[AUDIO_RECORDER_BUFFER_BYTES];
} e_badge_workspace __aligned(16);
/* While the codec/Flash worker owns PCM, render into this separate buffer. */
#define E_BADGE_AUDIO_DRAW_LINES 16U
static lv_color_t *e_badge_audio_pixels;
static bool e_badge_audio_active;

uint8_t *e_badge_display_audio_buffer(void)
{
    return (uint8_t *)&e_badge_workspace;
}

size_t e_badge_display_audio_buffer_size(void)
{
    return sizeof(e_badge_workspace);
}

void e_badge_display_set_audio_active(bool active)
{
    if (active == e_badge_audio_active)
        return;
    e_badge_audio_active = active;
    lv_disp_draw_buf_init(&e_badge_draw_buffer, active ? e_badge_audio_pixels : e_badge_workspace.menu, NULL,
                          active ? DISP_HOR_RES * E_BADGE_AUDIO_DRAW_LINES : E_BADGE_DRAW_PIXELS);
}

static void e_badge_display_flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels)
{
    const liot_lcd_area_t region = {area->x1, area->y1, area->x2, area->y2};
    int ret = liot_lcd_write_area(board_lcd, &region, (const uint16_t *)pixels, 0, LV_COLOR_16_SWAP != 0);

    if (ret != 0)
    {
        LOG_ERR("Display flush failed: (%d,%d)-(%d,%d), error %d", area->x1, area->y1, area->x2, area->y2,
                ret);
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
    /* Use the existing LVGL pool instead of reserving another full draw buffer.
     * Allocate before creating widgets so out-of-memory stops startup cleanly. */
    e_badge_audio_pixels = lv_mem_alloc(DISP_HOR_RES * E_BADGE_AUDIO_DRAW_LINES * sizeof(lv_color_t));
    if (!e_badge_audio_pixels)
    {
        LOG_ERR("Cannot allocate recorder draw buffer");
        return;
    }
    lv_disp_draw_buf_init(&e_badge_draw_buffer, e_badge_workspace.menu, NULL, E_BADGE_DRAW_PIXELS);
    lv_disp_drv_init(&e_badge_display_driver);
    e_badge_display_driver.hor_res = info->width;
    e_badge_display_driver.ver_res = info->height;
    e_badge_display_driver.flush_cb = e_badge_display_flush;
    e_badge_display_driver.draw_buf = &e_badge_draw_buffer;
    lv_disp_drv_register(&e_badge_display_driver);
    LOG_INF("LVGL partial buffer: %ux%u, %u bytes; image decoder cache=%u", DISP_HOR_RES, E_BADGE_DRAW_LINES,
            (unsigned)sizeof(e_badge_workspace.menu), LV_IMG_CACHE_DEF_SIZE);
}
