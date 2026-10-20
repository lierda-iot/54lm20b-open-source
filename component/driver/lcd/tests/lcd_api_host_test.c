/* Test the public contract with two different device tables and a fake port. */
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include "liot_lcd.c"

static unsigned lock_depth, refs, begins, ends, init_calls, fills, solids, strides;
static unsigned selected_id;
static int init_error, begin_error, end_error, brightness_error;
static uint8_t applied_brightness;
static const uint16_t *expected_pixels;

void liot_lcd_port_lock(void) { assert(lock_depth++ == 0); }
void liot_lcd_port_unlock(void) { assert(lock_depth-- == 1 && refs == 0); }
int liot_lcd_port_open(liot_lcd_handle_t h)
{
    assert(lock_depth == 1 && liot_lcd_internal_active(h));
    assert(h->config.interface.qspi.command_speed == 8000000U);
    return 0;
}
void liot_lcd_port_close(liot_lcd_handle_t h) { assert(h && lock_depth == 1 && refs == 0); }
int liot_lcd_port_begin(liot_lcd_handle_t h)
{
    assert(h && refs == 0 && lock_depth == 1);
    ++begins;
    if (begin_error) { return begin_error; }
    ++refs;
    return 0;
}
int liot_lcd_port_end(liot_lcd_handle_t h)
{
    assert(h && refs-- == 1 && lock_depth == 1);
    ++ends;
    return end_error;
}
int liot_lcd_port_brightness(liot_lcd_handle_t h, uint8_t value)
{
    assert(h && lock_depth == 1 && refs == 0);
    if (brightness_error) { return brightness_error; }
    applied_brightness = value;
    return 0;
}

static int device_init(liot_lcd_handle_t h)
{
    assert(refs == 1);
    selected_id = h->config.lcdDev->info.id;
    ++init_calls;
    return init_error;
}
static int device_fill(liot_lcd_handle_t h, uint16_t sx, uint16_t sy,
                        uint16_t ex, uint16_t ey, const void *p)
{
    assert(refs == 1 && h && sx == 1 && sy == 2 && ex == 2 && ey == 3 && p == expected_pixels);
    ++fills;
    return 0;
}
static int device_full(liot_lcd_handle_t h, uint16_t sx, uint16_t sy,
                        uint16_t ex, uint16_t ey, uint16_t color)
{
    assert(refs == 1 && sx == 0 && sy == 0 && ex == h->config.lcdDev->info.width - 1 &&
           ey == h->config.lcdDev->info.height - 1 && color == 0x1234);
    ++solids;
    return 0;
}
static int device_strided(liot_lcd_handle_t h, const liot_lcd_area_t *a,
                           const uint16_t *p, uint16_t stride, bool swap)
{
    assert(refs == 1 && h && a->x1 == 1 && p == expected_pixels && stride == 4 && swap);
    ++strides;
    return 0;
}
const liot_hal_lcdDev_t test_screen_a = {
    .func = {.init = device_init, .fill = device_fill, .full = device_full,
             .write_strided = device_strided},
    .info = {.id = 1, .interface = LIOT_LCD_INTERFACE_QSPI, .width = 360, .height = 360},
};
const liot_hal_lcdDev_t test_screen_b = {
    .func = {.init = device_init, .fill = device_fill, .full = device_full},
    .info = {.id = 2, .interface = LIOT_LCD_INTERFACE_QSPI, .width = 120, .height = 160},
};
LIOT_ADD_DISPLAY(test_screen_a);
LIOT_ADD_DISPLAY(test_screen_b);

int main(void)
{
    uint16_t pixels[8] = {0};
    expected_pixels = pixels;
    liot_lcd_config_t cfg = {
        .lcdDev = &test_screen_a,
        .interface = {.type = LIOT_LCD_INTERFACE_QSPI,
                      .qspi = {.speed = 64000000, .sync = true},
                      .blk = {.type = LIOT_LCD_BACKLIGHT_PWM, .initial_level = 95}},
    };
    liot_lcd_handle_t h = NULL, other = NULL;
    assert(liot_lcd_init_ex(NULL, &h) == -EINVAL && !h);
    assert(liot_lcd_init(NULL) == NULL);
    assert(liot_lcd_init_ex(&cfg, NULL) == -EINVAL);
    cfg.interface.qspi.speed = 51000000;
    assert(liot_lcd_init_ex(&cfg, &h) == -EINVAL && !h);
    cfg.interface.qspi.speed = 64000000;
    init_error = -EIO;
    assert(liot_lcd_init_ex(&cfg, &h) == -EIO && !h && begins == ends);
    init_error = 0;
    h = liot_lcd_init(&cfg);
    assert(h && selected_id == 1 && applied_brightness == 95);
    assert(liot_lcd_init_ex(&cfg, &other) == -EBUSY && !other);
    cfg.interface.qspi.speed = 8000000; /* The runtime configuration is copied. */
    assert(liot_lcd_get_frequency(h) == 64000000);
    assert(liot_lcd_get_info(h)->width == 360);
    assert(liot_lcd_write(h, 1, 2, 2, 3, pixels) == 0 && fills == 1);
    liot_lcd_area_t area = {1, 2, 2, 3};
    assert(liot_lcd_write_area_strided(h, &area, pixels, 4, 0, true) == 0 && strides == 1);
    assert(liot_lcd_write_area_strided(h, &area, pixels, 1, 0, false) == -EINVAL);
    assert(liot_lcd_write(h, 0, 0, 360, 1, pixels) == -EINVAL);
    assert(liot_lcd_write(h, 1, 2, 2, 3, NULL) == -EINVAL);
    assert(liot_lcd_write_area(h, NULL, pixels, 0, false) == -EINVAL);
    assert(liot_lcd_write_area((void *)1, &area, pixels, 0, false) == -EBADF);
    assert(liot_lcd_clear_screen(h, 0x1234) == 0 && solids == 1);
    assert(liot_lcd_refresh(h) == -ENOTSUP && liot_lcd_display_on(h) == -ENOTSUP);
    assert(liot_lcd_set_brightness(h, 101) == -EINVAL);
    brightness_error = -EIO;
    assert(liot_lcd_set_brightness(h, 30) == -EIO && liot_lcd_get_brightness(h) == 95);
    assert(liot_lcd_close(h) == -EIO && liot_lcd_get_info(h));
    brightness_error = 0;
    assert(liot_lcd_set_brightness(h, 30) == 0 && liot_lcd_get_brightness(h) == 30);
    begin_error = -ENODEV;
    unsigned old_ends = ends;
    assert(liot_lcd_write(h, 1, 2, 2, 3, pixels) == -ENODEV && ends == old_ends);
    begin_error = 0;
    end_error = -EIO;
    assert(liot_lcd_write(h, 1, 2, 2, 3, pixels) == -EIO);
    end_error = 0;
    assert(liot_lcd_close(h) == 0 && !liot_lcd_get_info(h));
    assert(liot_lcd_clear_screen(h, 0x1234) == -EBADF);
    cfg.lcdDev = &test_screen_b;
    h = liot_lcd_init(&cfg);
    assert(h && selected_id == 2 && liot_lcd_get_info(h)->height == 160);
    assert(liot_lcd_clear_screen(h, 0x1234) == 0 && solids == 2);
    assert(liot_lcd_write_area_strided(h, &area, pixels, 4, 0, true) == -ENOTSUP);
    assert(liot_lcd_close(h) == 0 && lock_depth == 0 && refs == 0);
    puts("PASS: device selection, dispatch, copied config, bounds, optional ops, rollback and locking");
    return 0;
}
