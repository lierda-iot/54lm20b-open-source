#include <errno.h>
#include <stdint.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include "gc9b72.h"
#include "lcd_animation.h"

#define BALL_RADIUS 20
#define REPORT_US 2000000ULL

static uint64_t clock_us(void)
{
    return k_cyc_to_us_floor64(k_cycle_get_64());
}

static uint16_t background_pixel(int x, int y)
{
    int dx = x - DISP_HOR_RES / 2;
    int dy = y - DISP_VER_RES / 2;
    int radius = MIN(DISP_HOR_RES, DISP_VER_RES) / 2 - 8;
    int distance = dx * dx + dy * dy;

    if (distance <= radius * radius && distance >= (radius - 2) * (radius - 2)) {
        return 0x2451; /* Circular teal border. */
    }
    if (x % 40 == 0 || y % 40 == 0) {
        return 0x10A5; /* Subtle grid. */
    }
    return (uint16_t)((1U << 11) | ((2U + y * 7U / DISP_VER_RES) << 5) |
                      (5U + y * 8U / DISP_VER_RES));
}

static void restore_background(uint16_t *pixels, int cx, int cy)
{
    for (int y = cy - BALL_RADIUS; y <= cy + BALL_RADIUS; ++y) {
        for (int x = cx - BALL_RADIUS; x <= cx + BALL_RADIUS; ++x) {
            pixels[y * DISP_HOR_RES + x] = background_pixel(x, y);
        }
    }
}

static void draw_ball(uint16_t *pixels, int cx, int cy)
{
    for (int dy = -BALL_RADIUS; dy <= BALL_RADIUS; ++dy) {
        for (int dx = -BALL_RADIUS; dx <= BALL_RADIUS; ++dx) {
            int distance = dx * dx + dy * dy;
            if (distance > BALL_RADIUS * BALL_RADIUS) {
                continue;
            }
            uint16_t color = distance > (BALL_RADIUS - 3) * (BALL_RADIUS - 3)
                                 ? 0xFD20 : 0xFFE0;
            if ((dx + 6) * (dx + 6) + (dy + 7) * (dy + 7) < 25) {
                color = 0xFFFF;
            }
            pixels[(cy + dy) * DISP_HOR_RES + cx + dx] = color;
        }
    }
}

/* Time-based triangle wave: late frames do not slow the motion itself. */
static int bounce(uint64_t elapsed_us, uint32_t period_us, int low, int high)
{
    uint32_t phase = elapsed_us % period_us;
    uint32_t half = period_us / 2U;
    uint32_t travel = phase <= half ? phase : period_us - phase;

    return low + (uint64_t)(high - low) * travel / half;
}

int lcd_animation_run(uint16_t *pixels)
{
    if (pixels == NULL) {
        return -EINVAL;
    }
    for (int y = 0; y < DISP_VER_RES; ++y) {
        for (int x = 0; x < DISP_HOR_RES; ++x) {
            pixels[y * DISP_HOR_RES + x] = background_pixel(x, y);
        }
    }
    printk("[LCD ANIM] bouncing ball, target=%u FPS, full-screen RGB565 writes\n",
           CONFIG_LCD_ANIMATION_FPS);

    const struct gc9b72_area full = {0, 0, DISP_HOR_RES - 1, DISP_VER_RES - 1};
    uint64_t start_us = clock_us();
    uint64_t report_us = start_us;
    uint64_t slot = 0;
    uint64_t work_us = 0;
    uint32_t frames = 0, overruns = 0, skipped = 0;
    int old_x = 0, old_y = 0;
    bool has_previous = false;

    for (;;) {
        /* Absolute deadlines distribute 33333/33334 us periods without drift.
         * Rendering and transfer consume this budget; sleep only the remainder. */
        uint64_t deadline_us = start_us + slot * 1000000ULL / CONFIG_LCD_ANIMATION_FPS;
        uint64_t now = clock_us();
        if (now < deadline_us) {
            k_sleep(K_USEC(deadline_us - now));
            now = clock_us();
        }
        uint64_t latest_slot = (now - start_us) * CONFIG_LCD_ANIMATION_FPS / 1000000ULL;
        if (latest_slot > slot) {
            skipped += latest_slot - slot;
            slot = latest_slot;
        }

        uint64_t frame_start_us = now;
        int x = bounce(now - start_us, 4000000U, DISP_HOR_RES / 4,
                       DISP_HOR_RES - DISP_HOR_RES / 4 - 1);
        int y = bounce(now - start_us, 3000000U, DISP_VER_RES / 4,
                       DISP_VER_RES - DISP_VER_RES / 4 - 1);
        if (has_previous) {
            restore_background(pixels, old_x, old_y);
        }
        draw_ball(pixels, x, y);
        old_x = x;
        old_y = y;
        has_previous = true;

        int ret = gc9b72_write_area(&full, pixels, 0, false);
        if (ret < 0) {
            printk("[LCD ANIM] display write failed: %d; animation stopped\n", ret);
            return ret;
        }
        uint64_t end_us = clock_us();
        work_us += end_us - frame_start_us;
        ++frames;
        ++slot;
        if (end_us > start_us + slot * 1000000ULL / CONFIG_LCD_ANIMATION_FPS) {
            ++overruns;
        }

        if (end_us - report_us >= REPORT_US) {
            uint32_t fps100 = (uint64_t)frames * 100000000ULL / (end_us - report_us);
            printk("[LCD ANIM] target=%u actual=%u.%02u FPS avg_work=%llu us overruns=%u skipped=%u\n",
                   CONFIG_LCD_ANIMATION_FPS, fps100 / 100U, fps100 % 100U,
                   (unsigned long long)(work_us / frames), overruns, skipped);
            report_us = end_us;
            frames = overruns = skipped = 0;
            work_us = 0;
        }
    }
}
