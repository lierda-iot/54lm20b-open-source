#include <errno.h>
#include <stdint.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include "lcd_board.h"
#include "lcd_animation.h"
#include "lcd_fps_overlay.h"

#define BALL_RADIUS 20
#define BALL_SPEED_MULTIPLIER 3U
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

static liot_lcd_area_t changed_area(int old_x, int old_y, int x, int y)
{
    return (liot_lcd_area_t){
        .x1 = MAX(0, MIN(old_x, x) - BALL_RADIUS),
        .y1 = MAX(0, MIN(old_y, y) - BALL_RADIUS),
        .x2 = MIN(DISP_HOR_RES - 1, MAX(old_x, x) + BALL_RADIUS),
        .y2 = MIN(DISP_VER_RES - 1, MAX(old_y, y) + BALL_RADIUS),
    };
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
    printk("[LCD ANIM] bouncing ball, target=%u FPS, mode=%s; initial full frame\n",
           CONFIG_LCD_ANIMATION_FPS,
           IS_ENABLED(CONFIG_LCD_ANIMATION_PARTIAL) ? "partial" : "full");

    const liot_lcd_area_t full = {0, 0, DISP_HOR_RES - 1, DISP_VER_RES - 1};
    int old_x = DISP_HOR_RES / 4;
    int old_y = DISP_VER_RES / 4;
    lcd_draw_fps(pixels, 0, false);
    draw_ball(pixels, old_x, old_y);
    int ret = liot_lcd_write_area(board_lcd, &full, pixels, 0, false);
    if (ret < 0) {
        printk("[LCD ANIM] initial frame failed: %d; animation stopped\n", ret);
        return ret;
    }

    /* Initialization is excluded from the steady-state update rate. */
    uint64_t start_us = clock_us();
    uint64_t report_us = start_us;
    uint64_t slot = 1;
    uint64_t work_us = 0;
    uint64_t frame_bytes = 0;
    uint32_t frames = 0, overruns = 0, skipped = 0;
    uint32_t fps100 = 0;
    bool fps_dirty = false;

    for (;;) {
        /* Absolute deadlines distribute fractional periods without drift.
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
        uint64_t motion_us = (now - start_us) * BALL_SPEED_MULTIPLIER;
        int x = bounce(motion_us, 4000000U, DISP_HOR_RES / 4,
                       DISP_HOR_RES - DISP_HOR_RES / 4 - 1);
        int y = bounce(motion_us, 3000000U, DISP_VER_RES / 4,
                       DISP_VER_RES - DISP_VER_RES / 4 - 1);
        liot_lcd_area_t area = IS_ENABLED(CONFIG_LCD_ANIMATION_PARTIAL)
                                     ? changed_area(old_x, old_y, x, y) : full;
        if (fps_dirty) {
            lcd_draw_fps(pixels, fps100, true);
            /* Include the label once per report in the same frame transfer. */
            area.x1 = MIN(area.x1, lcd_fps_area.x1);
            area.y1 = MIN(area.y1, lcd_fps_area.y1);
            area.x2 = MAX(area.x2, lcd_fps_area.x2);
            area.y2 = MAX(area.y2, lcd_fps_area.y2);
            fps_dirty = false;
        }
        restore_background(pixels, old_x, old_y);
        draw_ball(pixels, x, y);
        old_x = x;
        old_y = y;

        if (IS_ENABLED(CONFIG_LCD_ANIMATION_PARTIAL)) {
            /* The rectangle's rows are still 360 pixels apart in the canvas.
             * The driver packs only these columns into its existing wire buffer. */
            ret = liot_lcd_write_area_strided(board_lcd, &area,
                    pixels + (size_t)area.y1 * DISP_HOR_RES + area.x1,
                    DISP_HOR_RES, 0, false);
        } else {
            ret = liot_lcd_write_area(board_lcd, &full, pixels, 0, false);
        }
        if (ret < 0) {
            printk("[LCD ANIM] display write failed: %d; animation stopped\n", ret);
            return ret;
        }
        uint64_t end_us = clock_us();
        work_us += end_us - frame_start_us;
        frame_bytes += (uint32_t)(area.x2 - area.x1 + 1U) *
                       (area.y2 - area.y1 + 1U) * sizeof(uint16_t);
        ++frames;
        ++slot;
        if (end_us > start_us + slot * 1000000ULL / CONFIG_LCD_ANIMATION_FPS) {
            ++overruns;
        }

        if (end_us - report_us >= REPORT_US) {
            fps100 = (uint64_t)frames * 100000000ULL / (end_us - report_us);
            fps_dirty = true;
            printk("[LCD ANIM] target=%u actual=%u.%02u FPS avg_work=%llu us avg_bytes=%u overruns=%u skipped=%u\n",
                   CONFIG_LCD_ANIMATION_FPS, fps100 / 100U, fps100 % 100U,
                   (unsigned long long)(work_us / frames),
                   (uint32_t)(frame_bytes / frames), overruns, skipped);
            report_us = end_us;
            frames = overruns = skipped = 0;
            work_us = 0;
            frame_bytes = 0;
        }
    }
}
