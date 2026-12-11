/* Module settings adapted from OSPTEK (CC BY 4.0):
 * https://github.com/osptek/display-amoled-1.73inch-466x466
 * examples/esp32s3-idf5-co5300-qspi-lvgl-adapter-lvgl8/main/co5300_init_cmds.h
 * Changed address windows, coordinate offset and brightness for OpenSDK.
 */
/* CO5300 466x466 RGB565 protocol; no Zephyr/MSPI/GPIO/PWM dependency. */
#include "liot_lcdDev.h"
#include <errno.h>

#define CO5300_WIDTH 466
#define CO5300_HEIGHT 466
#define CO5300_X_OFFSET 6U
#define CO5300_Y_OFFSET 0U
#define CO5300_CHUNK_LINES 16
static uint8_t pixel_buf[CO5300_WIDTH * CO5300_CHUNK_LINES * 2U] __attribute__((aligned(4)));

/* --- Init command structure --- */
struct co5300_cmd
{
    uint8_t cmd;
    uint8_t data_len;
    uint8_t data[1];
    uint16_t delay_ms;
};

/* CO5300 QSPI RGB565 bring-up sequence. */
static const struct co5300_cmd init_sequence[] = {
    {0xFE, 1, {0x00}, 0}, {0x11, 0, {0}, 120},  {0xFE, 1, {0x00}, 0},  {0xC4, 1, {0x80}, 0},
    {0x36, 1, {0x00}, 0}, {0x3A, 1, {0x55}, 0}, {0x34, 0, {0}, 0},     {0x53, 1, {0x20}, 0},
    {0x63, 1, {0xFF}, 0}, {0x51, 1, {0x00}, 0}, {0x58, 1, {0x07}, 10}, {0x29, 0, {0}, 20},
};

static int transmit(liot_lcd_handle_t h, uint8_t cmd, const void *data, size_t length, bool pixels)
{
    const liot_lcd_packet_t packet = {
        .instruction = pixels ? 0x32 : 0x02,
        .address = (uint32_t)cmd << 8,
        .command_length = 1,
        .address_length = 3,
        .quad = pixels,
        .data = data,
        .length = length,
    };
    return liot_hal_lcd_transmit(h, &packet);
}

static int co5300_init(liot_lcd_handle_t h)
{
    for (size_t i = 0; i < sizeof(init_sequence) / sizeof(init_sequence[0]); ++i)
    {
        int ret = transmit(h, init_sequence[i].cmd, init_sequence[i].data,
                           init_sequence[i].data_len, false);
        if (ret < 0)
        {
            return ret;
        }
        if (init_sequence[i].delay_ms)
        {
            liot_hal_lcd_delay_ms(init_sequence[i].delay_ms);
        }
    }
    return 0;
}

static int co5300_addrset(liot_lcd_handle_t h, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    x1 += CO5300_X_OFFSET;
    x2 += CO5300_X_OFFSET;
    y1 += CO5300_Y_OFFSET;
    y2 += CO5300_Y_OFFSET;
    uint8_t columns[] = {x1 >> 8, x1 & 255, x2 >> 8, x2 & 255};
    uint8_t rows[] = {y1 >> 8, y1 & 255, y2 >> 8, y2 & 255};
    int ret = transmit(h, 0x2A, columns, sizeof(columns), false);
    return ret < 0 ? ret : transmit(h, 0x2B, rows, sizeof(rows), false);
}

static int co5300_write(liot_lcd_handle_t h, const liot_lcd_area_t *area, const uint16_t *source,
                        uint16_t stride, uint16_t solid, bool swap)
{
    if (!area || area->x1 < 0 || area->y1 < 0 || area->x2 < area->x1 || area->y2 < area->y1 ||
        area->x2 >= CO5300_WIDTH || area->y2 >= CO5300_HEIGHT)
    {
        return -EINVAL;
    }
    unsigned width = area->x2 - area->x1 + 1U;
    unsigned height = area->y2 - area->y1 + 1U;
    if (source && stride < width)
    {
        return -EINVAL;
    }
    for (unsigned line = 0; line < height;)
    {
        unsigned lines = height - line;
        if (lines > CO5300_CHUNK_LINES)
        {
            lines = CO5300_CHUNK_LINES;
        }
        for (unsigned row = 0; row < lines; ++row)
        {
            for (unsigned col = 0; col < width; ++col)
            {
                uint16_t color = source ? source[(size_t)(line + row) * stride + col] : solid;
                if (source && swap)
                {
                    color = (uint16_t)((color >> 8) | (color << 8));
                }
                size_t index = ((size_t)row * width + col) * 2U;
                pixel_buf[index] = color >> 8;
                pixel_buf[index + 1] = color & 255;
            }
        }
        int ret =
            co5300_addrset(h, area->x1, area->y1 + line, area->x2, area->y1 + line + lines - 1);
        if (ret == 0)
        {
            ret = transmit(h, 0x2C, pixel_buf, (size_t)width * lines * 2U, true);
        }
        if (ret < 0)
        {
            return ret;
        }
        line += lines;
    }
    return 0;
}

static int co5300_fill(liot_lcd_handle_t h, uint16_t sx, uint16_t sy, uint16_t ex, uint16_t ey,
                       const void *pixels)
{
    const liot_lcd_area_t area = {sx, sy, ex, ey};
    return co5300_write(h, &area, pixels, ex - sx + 1U, 0, false);
}
static int co5300_full(liot_lcd_handle_t h, uint16_t sx, uint16_t sy, uint16_t ex, uint16_t ey,
                       uint16_t color)
{
    const liot_lcd_area_t area = {sx, sy, ex, ey};
    return co5300_write(h, &area, NULL, 0, color, false);
}
static int co5300_strided(liot_lcd_handle_t h, const liot_lcd_area_t *area, const uint16_t *pixels,
                          uint16_t stride, bool swap)
{
    return co5300_write(h, area, pixels, stride, 0, swap);
}
static int co5300_display_on(liot_lcd_handle_t h, bool on)
{
    return transmit(h, on ? 0x29 : 0x28, NULL, 0, false);
}
static int co5300_sleep_in(liot_lcd_handle_t h, bool in)
{
    int ret = transmit(h, in ? 0x10 : 0x11, NULL, 0, false);
    if (ret == 0)
    {
        liot_hal_lcd_delay_ms(120);
    }
    return ret;
}

/* AMOLED luminance uses DCS 0x51 rather than a PWM backlight. */
static int co5300_set_brightness(liot_lcd_handle_t h, uint8_t percent)
{
    if (percent > 100)
    {
        return -EINVAL;
    }
    uint8_t value = ((unsigned)percent * 255U + 50U) / 100U;
    return transmit(h, 0x51, &value, sizeof(value), false);
}

const liot_hal_lcdDev_t liot_co5300_dev = {
    .func =
        {
            .init = co5300_init,
            .addrSet = co5300_addrset,
            .fill = co5300_fill,
            .full = co5300_full,
            .write_strided = co5300_strided,
            .display_on = co5300_display_on,
            .sleep_in = co5300_sleep_in,
            .set_brightness = co5300_set_brightness,
        },
    .info =
        {
            .id = 0x5300,
            .interface = LIOT_LCD_INTERFACE_QSPI,
            .width = CO5300_WIDTH,
            .height = CO5300_HEIGHT,
            .direction = LIOT_LCD_DIR_0_ANGLE,
            .color_depth = LIOT_LCD_COLOR_RGB565,
        },
};
