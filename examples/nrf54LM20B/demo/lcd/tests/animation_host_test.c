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
static uint16_t panel[DISP_HOR_RES * DISP_VER_RES];
static uint64_t now_us, animation_start_us;
static uint32_t write_us, writes, stop_at, sleeps, full_writes, partial_writes;
static uint32_t max_partial_pixels, stall_at;
static uint32_t label_updates, max_motion_pixels;
static bool check_schedule;
static char output[4096];
static size_t output_size;

uint64_t k_cycle_get_64(void) { return now_us; }

void k_sleep(uint64_t delay_us)
{
    assert(delay_us > 0 && delay_us <= 1000000U / CONFIG_LCD_ANIMATION_FPS + 1U);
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

static int transfer(const struct gc9b72_area *area, const uint16_t *pixels,
                    uint16_t stride)
{
    assert(area->x1 >= 0 && area->y1 >= 0 && area->x2 < DISP_HOR_RES &&
           area->y2 < DISP_VER_RES && area->x2 >= area->x1 && area->y2 >= area->y1);
    assert(pixels == image.pixels + area->y1 * DISP_HOR_RES + area->x1);
    assert(stride == DISP_HOR_RES);
    ++writes;
    if (writes > 1 && check_schedule) {
        assert(now_us == animation_start_us +
               (uint64_t)(writes - 1) * 1000000ULL / CONFIG_LCD_ANIMATION_FPS);
    }
    now_us += writes == 1 ? 20000 : write_us;
    if (writes == stall_at) {
        now_us += 2000000U / BALL_SPEED_MULTIPLIER; /* Large motion despite missed frames. */
    }
    if (writes == stop_at) {
        return -EIO;
    }
    if (writes == 1) {
        animation_start_us = now_us;
    }
    size_t width = area->x2 - area->x1 + 1;
    size_t height = area->y2 - area->y1 + 1;
    for (size_t row = 0; row < height; ++row) {
        memcpy(panel + (area->y1 + row) * DISP_HOR_RES + area->x1,
               pixels + row * stride, width * sizeof(uint16_t));
    }
    /* Simulate a real panel retaining pixels outside the write window.
     * Any omitted old pixels or incorrectly packed rows leave a mismatch. */
    assert(memcmp(panel, image.pixels, sizeof(panel)) == 0);
    return 0;
}

int gc9b72_write_area(const struct gc9b72_area *area, const uint16_t *pixels,
                      uint16_t solid_rgb565, bool swap_bytes)
{
    assert(area->x1 == 0 && area->y1 == 0 && area->x2 == 359 && area->y2 == 359);
    assert(!swap_bytes && solid_rgb565 == 0);
    ++full_writes;
    return transfer(area, pixels, DISP_HOR_RES);
}

int gc9b72_write_area_strided(const struct gc9b72_area *area, const uint16_t *pixels,
                              uint16_t stride, uint16_t solid_rgb565, bool swap_bytes)
{
    assert(IS_ENABLED(CONFIG_LCD_ANIMATION_PARTIAL));
    assert(!swap_bytes && solid_rgb565 == 0);
    ++partial_writes;
    uint32_t count = (area->x2 - area->x1 + 1U) * (area->y2 - area->y1 + 1U);
    max_partial_pixels = MAX(max_partial_pixels, count);
    if (area->y1 == lcd_fps_area.y1) {
        assert(area->x1 <= lcd_fps_area.x1 && area->x2 >= lcd_fps_area.x2);
        ++label_updates;
    } else {
        max_motion_pixels = MAX(max_motion_pixels, count);
    }
    return transfer(area, pixels, stride);
}

static void reset(uint32_t latency_us, uint32_t fail_at)
{
    now_us = animation_start_us = 0;
    write_us = latency_us;
    writes = sleeps = full_writes = partial_writes = max_partial_pixels = stall_at = 0;
    label_updates = max_motion_pixels = 0;
    stop_at = fail_at;
    check_schedule = false;
    output_size = 0;
    output[0] = '\0';
    memset(panel, 0, sizeof(panel));
    image.before = 0x1234;
    image.after = 0x5678;
}

int main(void)
{
    assert(bounce(0, 4000000, 90, 269) == 90);
    assert(bounce(2000000, 4000000, 90, 269) == 269);
    assert(bounce(4000000, 4000000, 90, 269) == 90);
    struct gc9b72_area edge = changed_area(0, 0, 359, 359);
    assert(edge.x1 == 0 && edge.y1 == 0 && edge.x2 == 359 && edge.y2 == 359);
    struct gc9b72_area overlapping = changed_area(90, 90, 91, 91);
    assert(overlapping.x1 == 70 && overlapping.y1 == 70 &&
           overlapping.x2 == 111 && overlapping.y2 == 111);
    for (uint64_t t = 0; t < 12000000; t += 8333) {
        int x = bounce(t, 4000000, 90, 269);
        int y = bounce(t, 3000000, 90, 269);
        assert(x >= BALL_RADIUS && x + BALL_RADIUS < DISP_HOR_RES);
        assert(y >= BALL_RADIUS && y + BALL_RADIUS < DISP_VER_RES);
    }

    uint32_t updates = CONFIG_LCD_ANIMATION_FPS * 10U;
    uint32_t fast_us = IS_ENABLED(CONFIG_LCD_ANIMATION_PARTIAL) ? 500 : 20000;
    reset(fast_us, updates + 2U);
    check_schedule = true;
    assert(lcd_animation_run(image.pixels) == -EIO);
    assert(writes == updates + 2U && sleeps == updates + 1U);
    assert(now_us == 20000ULL + (updates + 1ULL) * 1000000ULL /
                     CONFIG_LCD_ANIMATION_FPS + fast_us);
    assert(image.before == 0x1234 && image.after == 0x5678);
    assert(strstr(output, "animation stopped") && strstr(output, "overruns=0 skipped=0"));
    if (IS_ENABLED(CONFIG_LCD_ANIMATION_PARTIAL)) {
        assert(full_writes == 1 && partial_writes == updates + 1U);
        assert(label_updates >= 4 && max_motion_pixels < 60U * 60U);
    } else {
        assert(full_writes == writes && partial_writes == 0);
    }

    reset(50000, 83);
    assert(lcd_animation_run(image.pixels) == -EIO);
    assert(sleeps == 1 && writes == 83);
    assert(strstr(output, "actual=20.00 FPS"));
    assert(strstr(output, "overruns=40 skipped="));
    assert(image.before == 0x1234 && image.after == 0x5678);
    /* Slow writes produce a measured 20 FPS, independent of target 30/120.
     * Check the displayed glyphs, including cleared background and decimals. */
    static uint16_t expected_label[DISP_HOR_RES * DISP_VER_RES];
    lcd_draw_fps(expected_label, 2000, true);
    for (int y = lcd_fps_area.y1; y <= lcd_fps_area.y2; ++y) {
        for (int x = lcd_fps_area.x1; x <= lcd_fps_area.x2; ++x) {
            assert(panel[y * DISP_HOR_RES + x] == expected_label[y * DISP_HOR_RES + x]);
        }
    }

    reset(500, 45);
    stall_at = 3;
    assert(lcd_animation_run(image.pixels) == -EIO);
    if (IS_ENABLED(CONFIG_LCD_ANIMATION_PARTIAL)) {
        assert(full_writes == 1 && max_partial_pixels > DISP_BUF_SIZE);
    }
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
    reset(500, 1);
    assert(lcd_animation_run(image.pixels) == -EIO && writes == 1 && sleeps == 0);
    assert(strstr(output, "initial frame failed"));
    reset(500, 2);
    assert(lcd_animation_run(image.pixels) == -EIO && writes == 2);
    assert(lcd_animation_run(NULL) == -EINVAL);

    printf("PASS: %u FPS %s pacing, panel reconstruction, large jumps and errors\n",
           CONFIG_LCD_ANIMATION_FPS, IS_ENABLED(CONFIG_LCD_ANIMATION_PARTIAL) ? "partial" : "full");
    return 0;
}
