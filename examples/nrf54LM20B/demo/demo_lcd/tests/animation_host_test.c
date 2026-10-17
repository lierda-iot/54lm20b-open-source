#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "../lcd_animation.c"

static struct {
    uint16_t before;
    uint16_t pixels[DISP_HOR_RES * DISP_VER_RES];
    uint16_t after;
} image;
static uint64_t now_us;
static uint32_t write_us, writes, stop_at, sleeps;
static char output[4096];
static size_t output_size;

uint64_t k_cycle_get_64(void) { return now_us; }

void k_sleep(uint64_t delay_us)
{
    assert(delay_us > 0 && delay_us <= 33334);
    ++sleeps;
    now_us += delay_us;
}

int printk(const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    int count = vsnprintf(output + output_size, sizeof(output) - output_size, format, ap);
    va_end(ap);
    assert(count >= 0 && (size_t)count < sizeof(output) - output_size);
    output_size += count;
    return count;
}

int gc9b72_write_area(const struct gc9b72_area *area, const uint16_t *pixels,
                      uint16_t solid_rgb565, bool swap_bytes)
{
    assert(area->x1 == 0 && area->y1 == 0 && area->x2 == 359 && area->y2 == 359);
    assert(pixels == image.pixels && !swap_bytes && solid_rgb565 == 0);
    ++writes;
    if (write_us == 20000) {
        /* Every frame starts on the rational 30 Hz schedule, even at 10 s. */
        assert(now_us == (uint64_t)(writes - 1) * 1000000ULL / 30U);
    }
    now_us += write_us;
    return writes == stop_at ? -EIO : 0;
}

static void reset(uint32_t latency_us, uint32_t fail_at)
{
    now_us = 0;
    write_us = latency_us;
    writes = sleeps = 0;
    stop_at = fail_at;
    output_size = 0;
    output[0] = '\0';
    image.before = 0x1234;
    image.after = 0x5678;
}

int main(void)
{
    assert(bounce(0, 4000000, 90, 269) == 90);
    assert(bounce(2000000, 4000000, 90, 269) == 269);
    assert(bounce(4000000, 4000000, 90, 269) == 90);
    for (uint64_t t = 0; t < 12000000; t += 33333) {
        int x = bounce(t, 4000000, 90, 269);
        int y = bounce(t, 3000000, 90, 269);
        assert(x >= BALL_RADIUS && x + BALL_RADIUS < DISP_HOR_RES);
        assert(y >= BALL_RADIUS && y + BALL_RADIUS < DISP_VER_RES);
    }

    reset(20000, 301);
    assert(lcd_animation_run(image.pixels) == -EIO);
    assert(writes == 301 && sleeps == 300 && now_us == 10020000);
    assert(image.before == 0x1234 && image.after == 0x5678);
    assert(strstr(output, "target=30") && strstr(output, "animation stopped"));
    assert(strstr(output, "overruns=0 skipped=0"));

    reset(50000, 61);
    assert(lcd_animation_run(image.pixels) == -EIO);
    assert(sleeps == 0 && writes == 61);
    assert(strstr(output, "actual=20.00 FPS"));
    assert(strstr(output, "overruns=40 skipped=19"));
    assert(image.before == 0x1234 && image.after == 0x5678);

    restore_background(image.pixels, 90, 90);
    draw_ball(image.pixels, 90, 90);
    assert(image.pixels[90 * DISP_HOR_RES + 90] != background_pixel(90, 90));
    restore_background(image.pixels, 90, 90);
    for (int y = 70; y <= 110; ++y) {
        for (int x = 70; x <= 110; ++x) {
            assert(image.pixels[y * DISP_HOR_RES + x] == background_pixel(x, y));
        }
    }
    reset(20000, 1);
    assert(lcd_animation_run(image.pixels) == -EIO && writes == 1 && sleeps == 0);
    assert(lcd_animation_run(NULL) == -EINVAL);

    puts("PASS: 30 FPS pacing, long-run drift, late-frame skips, sprite restore and errors");
    return 0;
}
