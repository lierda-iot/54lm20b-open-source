/* GC9B72 360x360 RGB565 protocol; no Zephyr/MSPI/GPIO/PWM dependency. */
#include "liot_lcdDev.h"
#include <errno.h>

#define GC9B72_WIDTH 360
#define GC9B72_HEIGHT 360
#ifdef CONFIG_OPENSDK_LCD_GC9B72_CHUNK_LINES
#define GC9B72_CHUNK_LINES CONFIG_OPENSDK_LCD_GC9B72_CHUNK_LINES
#else
#define GC9B72_CHUNK_LINES 40
#endif
static uint8_t pixel_buf[GC9B72_WIDTH * GC9B72_CHUNK_LINES * 2U]
    __attribute__((aligned(4)));

/* --- Init command structure --- */
struct gc9b72_cmd {
    uint8_t cmd;
    uint8_t data_len;
    uint8_t data[32];
    uint16_t delay_ms;
};

static const struct gc9b72_cmd init_sequence[] = {
    {0xFE, 0, {}, 0},
    {0xEF, 0, {}, 0},
    {0x80, 1, {0x19}, 0},
    {0x82, 1, {0x09}, 0},
    {0x83, 1, {0x03}, 0},
    {0x88, 1, {0x00}, 0},
    {0x89, 1, {0x38}, 0},
    {0x8A, 1, {0x40}, 0},
    {0x8B, 1, {0x0A}, 0},
    {0x8C, 1, {0x00}, 0},
    {0x81, 1, {0xFF}, 0},
    {0x84, 1, {0xFF}, 0},
    {0x85, 1, {0xFF}, 0},
    {0x86, 1, {0xFF}, 0},
    {0x87, 1, {0xFF}, 0},
    {0x8E, 1, {0xFF}, 0},
    {0x8F, 1, {0xFF}, 0},
    {0x98, 1, {0x3E}, 0},
    {0x99, 1, {0x3E}, 0},
    {0x7D, 1, {0x72}, 0},
    {0x70, 10, {0x02, 0x03, 0x03, 0x06, 0x03, 0x03, 0x09, 0x07,
                 0x09, 0x03}, 0},
    {0x90, 4, {0x06, 0x06, 0x01, 0x01}, 0},
    {0x93, 3, {0x02, 0xFF, 0x00}, 0},
    {0xCB, 1, {0x02}, 0},
    {0xFB, 2, {0x00, 0x00}, 0},
    {0xF6, 1, {0xC0}, 0},
    {0x6C, 7, {0x00, 0x00, 0x22, 0x00, 0xCC, 0x04, 0x58}, 0},
    {0xAA, 2, {0x0B, 0x00}, 0},
    {0xEC, 1, {0x07}, 0},
    {0xF9, 1, {0x40}, 0},
    {0xEB, 2, {0x01, 0x67}, 0},
    {0x74, 6, {0x01, 0x60, 0x00, 0x00, 0x00, 0x00}, 0},
    {0xB5, 3, {0x14, 0x14, 0x14}, 0},
    {0x6E, 32, {0x0B, 0x0B, 0x09, 0x09, 0x13, 0x13, 0x11, 0x11,
                0x16, 0x15, 0x01, 0x04, 0x00, 0x0D, 0x1D, 0x00,
                0x00, 0x1D, 0x0D, 0x00, 0x04, 0x08, 0x15, 0x16,
                0x12, 0x12, 0x14, 0x14, 0x0A, 0x0A, 0x0C, 0x0C}, 0},
    {0x60, 4, {0x38, 0x1C, 0x13, 0x56}, 0},
    {0x61, 4, {0xF8, 0x0A, 0x13, 0x56}, 0},
    {0x62, 4, {0xF8, 0x0B, 0x13, 0x56}, 0},
    {0x63, 4, {0x38, 0x1C, 0x13, 0x56}, 0},
    {0x64, 6, {0x38, 0x20, 0x72, 0xF8, 0x13, 0x56}, 0},
    {0x65, 6, {0x78, 0x1A, 0x70, 0x0B, 0x56, 0x13}, 0},
    {0x66, 6, {0x38, 0x24, 0x72, 0xFC, 0x13, 0x56}, 0},
    {0x68, 7, {0xB3, 0x08, 0x0E, 0x08, 0x0E, 0x0A, 0x0A}, 0},
    {0x69, 7, {0xB3, 0x08, 0x0E, 0x08, 0x0E, 0x0A, 0x0A}, 0},
    {0x6A, 2, {0x00, 0x00}, 0},
    {0x3A, 1, {0x05}, 0},
    {0x36, 1, {0x08}, 0},
    {0x7C, 2, {0xB6, 0x29}, 0},
    {0xAC, 1, {0x40}, 0},
    {0xC3, 1, {0x1A}, 0},
    {0xC4, 1, {0x24}, 0},
    {0xC9, 1, {0x2F}, 0},
    {0xF0, 6, {0x11, 0x17, 0x08, 0x06, 0x05, 0x38}, 0},
    {0xF1, 6, {0x4D, 0x72, 0x72, 0x2D, 0x34, 0x8F}, 0},
    {0xF2, 6, {0x11, 0x17, 0x08, 0x06, 0x05, 0x38}, 0},
    {0xF3, 6, {0x4D, 0x72, 0x72, 0x2D, 0x34, 0x8F}, 0},
    {0xB4, 1, {0x0A}, 0},
    // {0x35, 1, {0x00}, 0},
    {0xFE, 0, {}, 0},
    {0xEE, 0, {}, 0},
    {0x11, 0, {}, 120}, /* Sleep Out */
    {0x29, 0, {}, 20},   /* Display On */
};

static int transmit(liot_lcd_handle_t h, uint8_t cmd, const void *data,
                    size_t length, bool pixels)
{
    const liot_lcd_packet_t packet = {
        .instruction = pixels ? 0x32 : 0x02,
        .address = (uint32_t)cmd << 8,
        .command_length = 1, .address_length = 3, .quad = pixels,
        .data = data, .length = length,
    };
    return liot_hal_lcd_transmit(h, &packet);
}

static int gc9b72_init(liot_lcd_handle_t h)
{
    for (size_t i = 0; i < sizeof(init_sequence) / sizeof(init_sequence[0]); ++i) {
        int ret = transmit(h, init_sequence[i].cmd, init_sequence[i].data,
                            init_sequence[i].data_len, false);
        if (ret < 0) { return ret; }
        if (init_sequence[i].delay_ms) { liot_hal_lcd_delay_ms(init_sequence[i].delay_ms); }
    }
    return 0;
}

static int gc9b72_addrset(liot_lcd_handle_t h, uint16_t x1, uint16_t y1,
                           uint16_t x2, uint16_t y2)
{
    uint8_t columns[] = {x1 >> 8, x1 & 255, x2 >> 8, x2 & 255};
    uint8_t rows[] = {y1 >> 8, y1 & 255, y2 >> 8, y2 & 255};
    int ret = transmit(h, 0x2A, columns, sizeof(columns), false);
    return ret < 0 ? ret : transmit(h, 0x2B, rows, sizeof(rows), false);
}

static int gc9b72_write(liot_lcd_handle_t h, const liot_lcd_area_t *area,
                        const uint16_t *source, uint16_t stride, uint16_t solid, bool swap)
{
    if (!area || area->x1 < 0 || area->y1 < 0 || area->x2 < area->x1 ||
        area->y2 < area->y1 || area->x2 >= GC9B72_WIDTH || area->y2 >= GC9B72_HEIGHT) {
        return -EINVAL;
    }
    unsigned width = area->x2 - area->x1 + 1U;
    unsigned height = area->y2 - area->y1 + 1U;
    if (source && stride < width) { return -EINVAL; }
    for (unsigned line = 0; line < height;) {
        unsigned lines = height - line;
        if (lines > GC9B72_CHUNK_LINES) { lines = GC9B72_CHUNK_LINES; }
        for (unsigned row = 0; row < lines; ++row) {
            for (unsigned col = 0; col < width; ++col) {
                uint16_t color = source ? source[(size_t)(line + row) * stride + col] : solid;
                if (source && swap) { color = (uint16_t)((color >> 8) | (color << 8)); }
                size_t index = ((size_t)row * width + col) * 2U;
                pixel_buf[index] = color >> 8;
                pixel_buf[index + 1] = color & 255;
            }
        }
        int ret = gc9b72_addrset(h, area->x1, area->y1 + line, area->x2,
                                 area->y1 + line + lines - 1);
        if (ret == 0) { ret = transmit(h, 0x2C, pixel_buf, (size_t)width * lines * 2U, true); }
        if (ret < 0) { return ret; }
        line += lines;
    }
    return 0;
}

static int gc9b72_fill(liot_lcd_handle_t h, uint16_t sx, uint16_t sy,
                        uint16_t ex, uint16_t ey, const void *pixels)
{
    const liot_lcd_area_t area = {sx, sy, ex, ey};
    return gc9b72_write(h, &area, pixels, ex - sx + 1U, 0, false);
}
static int gc9b72_full(liot_lcd_handle_t h, uint16_t sx, uint16_t sy,
                        uint16_t ex, uint16_t ey, uint16_t color)
{
    const liot_lcd_area_t area = {sx, sy, ex, ey};
    return gc9b72_write(h, &area, NULL, 0, color, false);
}
static int gc9b72_strided(liot_lcd_handle_t h, const liot_lcd_area_t *area,
                           const uint16_t *pixels, uint16_t stride, bool swap)
{
    return gc9b72_write(h, area, pixels, stride, 0, swap);
}
static int gc9b72_display_on(liot_lcd_handle_t h, bool on)
{
    return transmit(h, on ? 0x29 : 0x28, NULL, 0, false);
}
static int gc9b72_sleep_in(liot_lcd_handle_t h, bool in)
{
    int ret = transmit(h, in ? 0x10 : 0x11, NULL, 0, false);
    if (ret == 0) { liot_hal_lcd_delay_ms(in ? 20 : 120); }
    return ret;
}

const liot_hal_lcdDev_t liot_gc9b72_dev = {
    .func = {
        .init = gc9b72_init,
        .addrSet = gc9b72_addrset,
        .fill = gc9b72_fill,
        .full = gc9b72_full,
        .write_strided = gc9b72_strided,
        .display_on = gc9b72_display_on,
        .sleep_in = gc9b72_sleep_in,
    },
    .info = {
        .id = 0x9B72, .interface = LIOT_LCD_INTERFACE_QSPI,
        .width = GC9B72_WIDTH, .height = GC9B72_HEIGHT,
        .direction = LIOT_LCD_DIR_0_ANGLE, .color_depth = LIOT_LCD_COLOR_RGB565,
    },
};
