/* Test the real display write path; mock only Zephyr/MSPI hardware APIs. */
#include <assert.h>
#include <stdio.h>
#include "liot_lcd.c"
#include "liot_lcd_port.c"
#include "liot_lcdDev_GC9B72.c"
#include "lcd_board.c"

const struct device host_device = {0};
#if CONFIG_OPENSDK_LCD_FREQ_HZ == 64000000
struct fake_pad host_pad;
#endif
static bool initializing;
static int refs, pm_get_calls, pm_put_calls, packets, chunks, emitted_pixels;
static int fail_pm, fail_pixels, fail_quad;
static uint16_t wx1, wx2, wy1, wy2;
static enum mspi_io_mode io_mode;
static const uint16_t *expected;
static uint16_t solid;

int pm_device_runtime_get(const struct device *dev)
{
    (void)dev;
    ++pm_get_calls;
    if (fail_pm) return -ENODEV;
    ++refs;
    return 0;
}
int pm_device_runtime_put(const struct device *dev)
{
    (void)dev;
    assert(refs == 1);
    --refs;
    ++pm_put_calls;
    return 0;
}
int mspi_dev_config(const struct device *dev, const struct mspi_dev_id *id,
                    int mask, const struct mspi_dev_cfg *cfg)
{
    (void)dev; (void)id;
    assert(mask == (MSPI_DEVICE_CONFIG_IO_MODE | MSPI_DEVICE_CONFIG_FREQUENCY) ||
           (initializing && mask == MSPI_DEVICE_CONFIG_ALL));
    assert(cfg->freq == (cfg->io_mode == MSPI_IO_MODE_QUAD_1_1_4 ?
                        board_lcd_requested_frequency() :
                        (board_lcd_requested_frequency() == 64000000 ? 8000000 : board_lcd_requested_frequency())));
    if (fail_quad && cfg->io_mode == MSPI_IO_MODE_QUAD_1_1_4) return -EIO;
    io_mode = cfg->io_mode;
    return 0;
}
int mspi_transceive(const struct device *dev, const struct mspi_dev_id *id,
                    const struct mspi_xfer *xfer)
{
    (void)dev; (void)id;
    assert(refs == 1); /* Outer PM reference spans every window/pixel packet. */
    assert(xfer->num_packet == 1 && xfer->cmd_length == 1 && xfer->addr_length == 3);
    assert(!xfer->async && !xfer->hold_ce);
    const struct mspi_xfer_packet *packet = xfer->packets;
    const uint8_t *bytes = packet->data_buf;
    if (initializing) { return 0; }
    ++packets;
    if (packet->cmd == 0x02) {
        assert(io_mode == MSPI_IO_MODE_SINGLE && packet->num_bytes == 4);
        uint16_t a = (bytes[0] << 8) | bytes[1];
        uint16_t b = (bytes[2] << 8) | bytes[3];
        if (packet->address == 0x002A00) { wx1 = a; wx2 = b; }
        else { assert(packet->address == 0x002B00); wy1 = a; wy2 = b; }
    } else {
        assert(packet->cmd == 0x32 && packet->address == 0x002C00);
        assert(io_mode == MSPI_IO_MODE_QUAD_1_1_4);
        assert(((uintptr_t)bytes & 3) == 0);
        assert(wy2 - wy1 + 1 <= DISP_BUF_LINES);
        assert(packet->num_bytes == (wx2 - wx1 + 1U) * (wy2 - wy1 + 1U) * 2U);
        ++chunks;
        if (fail_pixels) return -EIO;
        for (size_t i = 0; i < packet->num_bytes; i += 2) {
            uint16_t value = expected ? expected[emitted_pixels] : solid;
            assert(bytes[i] == (value >> 8) && bytes[i + 1] == (value & 255));
            ++emitted_pixels;
        }
    }
    return 0;
}

static void reset(void)
{
    refs = pm_get_calls = pm_put_calls = packets = chunks = emitted_pixels = 0;
    fail_pm = fail_pixels = fail_quad = 0;
    io_mode = MSPI_IO_MODE_SINGLE;
}

int main(void)
{
    initializing = true;
    assert(board_lcd_init() == 0);
    initializing = false;
    uint16_t colors[1001];
    for (unsigned i = 0; i < 1001; ++i) colors[i] = (uint16_t)(i * 73);
    liot_lcd_area_t area = {5, 7, 24, 56}; /* 20x50: full block plus partial tail. */
    expected = colors + 1; /* Source need not be four-byte aligned. */
    reset();
    assert(liot_lcd_write_area(board_lcd, &area, expected, 0, false) == 0);
    assert(chunks == 2 && packets == 6 && emitted_pixels == 1000);
    assert(wy1 == 47 && wy2 == 56);
    assert(pm_get_calls == 1 && pm_put_calls == 1 && refs == 0 && io_mode == MSPI_IO_MODE_SINGLE);
    /* The LVGL adapter describes swapped input storage explicitly. */
    uint16_t swapped[1001];
    for (unsigned i = 0; i < 1001; ++i)
        swapped[i] = (uint16_t)((colors[i] >> 8) | (colors[i] << 8));
    reset();
    assert(liot_lcd_write_area(board_lcd, &area, swapped + 1, 0, true) == 0);
    assert(emitted_pixels == 1000 && pm_put_calls == 1 && refs == 0);
    /* A sub-rectangle in a larger source must skip padding between rows,
     * including at the 40-row transfer boundary. */
    uint16_t padded[50 * 23 + 1];
    for (unsigned i = 0; i < ARRAY_SIZE(padded); ++i) padded[i] = 0xDEAD;
    for (unsigned row = 0; row < 50; ++row)
        for (unsigned col = 0; col < 20; ++col)
            padded[1 + row * 23 + col] = colors[1 + row * 20 + col];
    reset();
    assert(liot_lcd_write_area_strided(board_lcd, &area, padded + 1, 23, 0, false) == 0);
    assert(emitted_pixels == 1000 && chunks == 2 && pm_put_calls == 1 && refs == 0);
    for (unsigned row = 0; row < 50; ++row)
        for (unsigned col = 0; col < 20; ++col) {
            uint16_t value = padded[1 + row * 23 + col];
            padded[1 + row * 23 + col] = (uint16_t)((value >> 8) | (value << 8));
        }
    reset();
    assert(liot_lcd_write_area_strided(board_lcd, &area, padded + 1, 23, 0, true) == 0);
    assert(emitted_pixels == 1000 && pm_put_calls == 1 && refs == 0);
    reset();
    assert(liot_lcd_write_area_strided(board_lcd, &area, padded, 19, 0, false) == -EINVAL);
    assert(pm_get_calls == 0);
    assert(liot_lcd_write_area(board_lcd, NULL, padded, 0, false) == -EINVAL);
    assert(pm_get_calls == 0);
    reset();
    expected = NULL; solid = 0xF800;
    assert(liot_lcd_clear_screen(board_lcd, solid) == 0);
    assert(chunks == 9 && packets == 27 && emitted_pixels == 360 * 360);
    assert(refs == 0 && pm_put_calls == 1);
    reset(); fail_pixels = 1;
    assert(liot_lcd_write_area(board_lcd, &area, NULL, solid, false) == -EIO);
    assert(pm_put_calls == 1 && refs == 0 && io_mode == MSPI_IO_MODE_SINGLE);
    reset(); fail_quad = 1;
    assert(liot_lcd_write_area(board_lcd, &area, NULL, solid, false) == -EIO);
    assert(pm_put_calls == 1 && refs == 0 && chunks == 0);
    reset(); fail_pm = 1;
    assert(liot_lcd_write_area(board_lcd, &area, NULL, solid, false) == -ENODEV);
    assert(pm_put_calls == 0 && packets == 0);
    reset(); area.x1 = -1;
    assert(liot_lcd_write_area(board_lcd, &area, NULL, solid, false) == -EINVAL);
    assert(pm_get_calls == 0);
    puts("PASS: framing, contiguous/strided RGB565, alignment, PM balance and failures");
    return 0;
}
