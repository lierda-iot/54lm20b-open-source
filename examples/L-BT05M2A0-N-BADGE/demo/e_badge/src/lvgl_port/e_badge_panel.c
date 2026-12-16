/* Application-local GC9B72 adapter. Shared drivers and other demos are intact. */
#include "e_badge_panel.h"
#include "liot_lcdDev.h"
#include <errno.h>
LIOT_ADD_DISPLAY(liot_gc9b72_dev);
static liot_hal_lcdDev_t e_badge_panel;
int __real_liot_lcd_init_ex(const liot_lcd_config_t *, liot_lcd_handle_t *);

void e_badge_panel_swap_bytes(uint16_t *pixels, size_t count)
{
    for (size_t i = 0; i < count; ++i) { pixels[i] = __builtin_bswap16(pixels[i]); }
}
static int e_badge_panel_init(liot_lcd_handle_t handle)
{
    int ret = liot_gc9b72_dev.func.init(handle);
    if (ret) { return ret; }
    /* Numeric RGB565 from LVGL/GIF/PNG: clear MADCTL's BGR selection. */
    const uint8_t rgb = 0x00;
    const liot_lcd_packet_t packet = {.instruction = 0x02, .address = 0x36U << 8,
        .command_length = 1, .address_length = 3, .quad = false, .data = &rgb, .length = 1};
    return liot_hal_lcd_transmit(handle, &packet);
}
static int e_badge_panel_write(liot_lcd_handle_t handle, const liot_lcd_area_t *area,
                               const uint16_t *source, uint16_t stride, bool swap)
{
    if (!area || area->x1 < 0 || area->y1 < 0 || area->x2 < area->x1 || area->y2 < area->y1 ||
        area->x2 >= 360 || area->y2 >= 360) { return -EINVAL; }
    unsigned width = area->x2 - area->x1 + 1U, height = area->y2 - area->y1 + 1U;
    /* swap=true on a little-endian MCU means memory is already in LCD wire
     * order. Contiguous/aligned LVGL slices need no conversion or staging copy. */
    if (!source || !swap || stride != width || ((uintptr_t)source & 3U))
    { return liot_gc9b72_dev.func.write_strided(handle, area, source, stride, swap); }
    for (unsigned line = 0; line < height;)
    {
        unsigned lines = height - line;
        if (lines > 80) { lines = 80; } /* <=57600 bytes; next slice stays word aligned. */
        int ret = liot_gc9b72_dev.func.addrSet(handle, area->x1, area->y1 + line,
                                             area->x2, area->y1 + line + lines - 1);
        if (ret) { return ret; }
        const liot_lcd_packet_t packet = {.instruction = 0x32, .address = 0x2cU << 8,
            .command_length = 1, .address_length = 3, .quad = true,
            .data = source + (size_t)line * stride, .length = (size_t)width * lines * 2U};
        ret = liot_hal_lcd_transmit(handle, &packet);
        if (ret) { return ret; }
        line += lines;
    }
    return 0;
}
int __wrap_liot_lcd_init_ex(const liot_lcd_config_t *config, liot_lcd_handle_t *handle)
{
    if (!config || config->lcdDev != &liot_gc9b72_dev) { return __real_liot_lcd_init_ex(config, handle); }
    e_badge_panel = liot_gc9b72_dev;
    e_badge_panel.func.init = e_badge_panel_init;
    e_badge_panel.func.write_strided = e_badge_panel_write;
    liot_lcd_config_t adapted = *config;
    adapted.lcdDev = &e_badge_panel;
    /* The real service keeps its existing API lock and runtime-PM transaction. */
    return __real_liot_lcd_init_ex(&adapted, handle);
}
