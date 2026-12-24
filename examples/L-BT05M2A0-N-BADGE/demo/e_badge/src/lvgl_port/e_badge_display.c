#include "e_badge_display.h"
#include "lcd_board.h"
#include "lvgl.h"
#include "liot_codec_port.h"
#include "e_badge_album_codec.h"
#include "e_badge_panel.h"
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
    struct {
        uint8_t decoder[EB_ALBUM_WORK_BYTES - sizeof(struct liot_codec_pcm_storage)];
        struct liot_codec_pcm_storage queues;
    } audio;
    uint8_t album[EB_ALBUM_WORK_BYTES];
} e_badge_workspace __aligned(16);
/* While the codec/Flash worker owns PCM, render into this separate buffer. */
#define E_BADGE_AUDIO_DRAW_LINES 16U
static lv_color_t *e_badge_audio_pixels;
static bool e_badge_audio_active;
static bool e_badge_album_waiting, e_badge_refresh_active, e_badge_refresh_failed;
static uint64_t e_badge_refresh_begin;
static uint32_t e_badge_refresh_count, e_badge_refresh_us;

void e_badge_display_album_wait(bool wait)
{
    bool was_waiting = e_badge_album_waiting;
    e_badge_album_waiting = wait;
    lv_disp_t *display = lv_disp_get_default();
    if (!display) { return; }
    lv_timer_t *timer = _lv_disp_get_refr_timer(display);
    if (wait) { lv_timer_pause(timer); }
    else if (was_waiting) { lv_timer_resume(timer); lv_timer_ready(timer); }
}
uint32_t e_badge_display_refresh_count(void) { return e_badge_refresh_count; }
uint32_t e_badge_display_refresh_time_us(void) { return e_badge_refresh_us; }

uint8_t *e_badge_display_audio_buffer(void)
{
    return e_badge_workspace.audio.decoder;
}

uint8_t *e_badge_display_album_buffer(void)
{
    return e_badge_workspace.album;
}

size_t e_badge_display_audio_buffer_size(void)
{
    return sizeof(e_badge_workspace.audio.decoder);
}

/* The audio lease excludes both the menu draw buffer and album decoding. */
struct liot_codec_pcm_storage *liot_codec_port_pcm_storage(void)
{
    return &e_badge_workspace.audio.queues;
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
    /* Input-driven invalidation may resume LVGL's refresh timer. A decoded
     * future frame must still never reach the LCD before its presentation time. */
    if (e_badge_album_waiting) { lv_disp_flush_ready(driver); return; }
    if (!e_badge_refresh_active)
    {
        e_badge_refresh_begin = k_cycle_get_64();
        e_badge_refresh_active = true; e_badge_refresh_failed = false;
    }
    const liot_lcd_area_t region = {area->x1, area->y1, area->x2, area->y2};
    size_t count = (size_t)(area->x2 - area->x1 + 1) * (area->y2 - area->y1 + 1);
#if !LV_COLOR_16_SWAP
    e_badge_panel_swap_bytes((uint16_t *)pixels, count);
#endif
    int ret = liot_lcd_write_area(board_lcd, &region, (const uint16_t *)pixels, 0, true);
#if !LV_COLOR_16_SWAP
    /* Restore the LVGL buffer, including failed sends, before returning it. */
    e_badge_panel_swap_bytes((uint16_t *)pixels, count);
#endif

    if (ret != 0)
    {
        e_badge_refresh_failed = true;
        LOG_ERR("Display flush failed: (%d,%d)-(%d,%d), error %d", area->x1, area->y1, area->x2, area->y2,
                ret);
    }
    if (lv_disp_flush_is_last(driver))
    {
        e_badge_refresh_us = (uint32_t)k_cyc_to_us_floor64(k_cycle_get_64() - e_badge_refresh_begin);
        if (!e_badge_refresh_failed) { ++e_badge_refresh_count; }
        e_badge_refresh_active = false;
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
    LOG_INF("GC9B72 RGB mode: MADCTL=0x00; contiguous wire-order writes bypass staging buffer");
}
