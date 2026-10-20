#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include "gc9b72.h"
#include "lcd_video_bench.h"

#define VIDEO_SPEED_MULTIPLIER 2U

struct video_fps {
    uint32_t hundredths;
    bool ready;
};

/* 5x7 font: digits, F, P, S, dot, dash, space. No LVGL or extra framebuffer. */
static void draw_video_fps(uint16_t *pixels, const struct video_fps *fps)
{
    static const uint8_t font[][7] = {
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
        {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
        {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
        {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14},
        {31,16,16,30,16,16,16}, {30,17,17,30,16,16,16},
        {15,16,16,14,1,1,30}, {0,0,0,0,0,6,6},
        {0,0,0,31,0,0,0}, {0,0,0,0,0,0,0},
    };
    char text[24];
    if (fps->ready) {
        snprintf(text, sizeof(text), "FPS %u.%02u", fps->hundredths / 100U,
                 fps->hundredths % 100U);
    } else {
        snprintf(text, sizeof(text), "FPS --.--");
    }
    size_t length = 0;
    while (text[length]) { ++length; }
    const int left = (DISP_HOR_RES - (int)length * 12) / 2;
    const int top = 48;
    for (int y = top - 6; y < top + 20; ++y) {
        for (int x = left - 8; x < left + (int)length * 12 + 6; ++x) {
            pixels[y * DISP_HOR_RES + x] = 0x18e3; /* Quiet, dark background. */
        }
    }
    for (size_t i = 0; i < length; ++i) {
        char c = text[i];
        unsigned glyph = c >= '0' && c <= '9' ? (unsigned)(c - '0') :
                         c == 'F' ? 10 : c == 'P' ? 11 : c == 'S' ? 12 :
                         c == '.' ? 13 : c == '-' ? 14 : 15;
        for (int y = 0; y < 14; ++y) {
            for (int x = 0; x < 10; ++x) {
                if (font[glyph][y / 2] & (1U << (4 - x / 2))) {
                    pixels[(top + y) * DISP_HOR_RES + left + i * 12 + x] = 0xce59;
                }
            }
        }
    }
}

/* Periodic smoothstep: value and slope meet at the period boundary. */
static uint32_t gradient_weight(uint32_t position)
{
    uint32_t phase = position & 1023U;
    uint32_t t = (phase <= 512U ? phase : 1024U - phase) / 2U;
    return (t * t * (768U - 2U * t)) >> 16; /* 0..256 */
}

/* Soft moving gradients. Still regenerate and transfer every full frame;
 * no decoder, file I/O or additional image buffer is involved. */
static void render_video_frame(uint16_t *pixels, uint32_t sequence)
{
    uint32_t phase = (sequence * VIDEO_SPEED_MULTIPLIER) & 1023U;

    for (int y = 0; y < DISP_VER_RES; ++y) {
        uint32_t v = gradient_weight(y * 512U / DISP_VER_RES + 1024U - phase);
        for (int x = 0; x < DISP_HOR_RES; ++x) {
            uint32_t u = gradient_weight(x * 512U / DISP_HOR_RES + phase);
            uint32_t r = 32U + ((u * 48U + v * 40U) >> 8);
            uint32_t g = 48U + ((u * 48U + (256U - v) * 40U) >> 8);
            uint32_t b = 72U + (((256U - u) * 40U + v * 48U) >> 8);
            pixels[y * DISP_HOR_RES + x] = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
        }
    }
}

static int video_round(uint16_t *pixels, uint32_t *sequence, struct video_fps *fps)
{
    const struct gc9b72_area full = {0, 0, DISP_HOR_RES - 1, DISP_VER_RES - 1};
    const uint32_t bytes = DISP_HOR_RES * DISP_VER_RES * sizeof(uint16_t);
    uint64_t render_cycles = 0, tx_cycles = 0, frame_cycles = 0;
    uint64_t tx_min = UINT64_MAX, tx_max = 0;
    uint64_t frame_min = UINT64_MAX, frame_max = 0;

    if (IS_ENABLED(CONFIG_LCD_VIDEO_TX_ONLY)) {
        /* Prepare outside the timed window. Every write still sends all pixels. */
        render_video_frame(pixels, 0);
        draw_video_fps(pixels, fps);
    }

    for (uint32_t i = 0; i < CONFIG_LCD_BENCH_WARMUP_FRAMES; ++i) {
        if (!IS_ENABLED(CONFIG_LCD_VIDEO_TX_ONLY)) {
            render_video_frame(pixels, (*sequence)++);
            draw_video_fps(pixels, fps);
        }
        int ret = gc9b72_write_area(&full, pixels, 0, false);
        if (ret < 0) {
            printk("[LCD VIDEO] warmup failed: frame=%u error=%d\n", i + 1U, ret);
            return ret;
        }
    }

    /* Warmup and serial reports are excluded. */
    uint64_t wall_start = k_cycle_get_64();
    uint64_t window_start = wall_start;
    uint32_t window_frames = 0;
    for (uint32_t i = 0; i < CONFIG_LCD_BENCH_FRAMES; ++i) {
        uint64_t start = k_cycle_get_64();
        uint64_t generated = start;
        if (!IS_ENABLED(CONFIG_LCD_VIDEO_TX_ONLY)) {
            render_video_frame(pixels, (*sequence)++);
            draw_video_fps(pixels, fps);
            generated = k_cycle_get_64();
        }
        int ret = gc9b72_write_area(&full, pixels, 0, false);
        uint64_t end = k_cycle_get_64();
        if (ret < 0) {
            printk("[LCD VIDEO] ABORT: completed=%u failed_frame=%u error=%d\n",
                   i, i + 1U, ret);
            return ret;
        }
        /* Only completed writes count. The next image displays this measured
         * generation + transfer rate; overlay drawing is included in timing. */
        if (!IS_ENABLED(CONFIG_LCD_VIDEO_TX_ONLY)) {
            ++window_frames;
            uint64_t window_us = k_cyc_to_us_floor64(end - window_start);
            if (window_us >= 1000000ULL) {
                fps->hundredths = (uint64_t)window_frames * 100000000ULL / window_us;
                fps->ready = true;
                window_start = end;
                window_frames = 0;
            }
        }
        uint64_t tx = end - generated;
        uint64_t frame = end - start;
        render_cycles += generated - start;
        tx_cycles += tx;
        frame_cycles += frame;
        tx_min = MIN(tx_min, tx);
        tx_max = MAX(tx_max, tx);
        frame_min = MIN(frame_min, frame);
        frame_max = MAX(frame_max, frame);
    }
    uint64_t wall_us = k_cyc_to_us_floor64(k_cycle_get_64() - wall_start);
    uint64_t tx_us = k_cyc_to_us_floor64(tx_cycles);
    if (tx_us == 0 || wall_us == 0) {
        printk("[LCD VIDEO] invalid timer measurement\n");
        return -ERANGE;
    }
    uint32_t tx_fps100 = (uint64_t)CONFIG_LCD_BENCH_FRAMES * 100000000ULL / tx_us;
    uint32_t e2e_fps100 = (uint64_t)CONFIG_LCD_BENCH_FRAMES * 100000000ULL / wall_us;
    fps->hundredths = e2e_fps100;
    fps->ready = true;
    uint32_t kib_s = (uint64_t)bytes * CONFIG_LCD_BENCH_FRAMES * 1000000ULL / wall_us / 1024U;
    printk("[LCD VIDEO] frames=%u errors=0 bytes/frame=%u render_avg=%llu us\n",
           CONFIG_LCD_BENCH_FRAMES, bytes,
           (unsigned long long)(k_cyc_to_us_floor64(render_cycles) / CONFIG_LCD_BENCH_FRAMES));
    printk("[LCD VIDEO] tx_avg=%llu us tx_min=%llu us tx_max=%llu us\n",
           (unsigned long long)(tx_us / CONFIG_LCD_BENCH_FRAMES),
           (unsigned long long)k_cyc_to_us_floor64(tx_min),
           (unsigned long long)k_cyc_to_us_floor64(tx_max));
    printk("[LCD VIDEO] frame_avg=%llu us frame_min=%llu us frame_max=%llu us\n",
           (unsigned long long)(k_cyc_to_us_floor64(frame_cycles) / CONFIG_LCD_BENCH_FRAMES),
           (unsigned long long)k_cyc_to_us_floor64(frame_min),
           (unsigned long long)k_cyc_to_us_floor64(frame_max));
    printk("[LCD VIDEO] tx_fps=%u.%02u e2e_fps=%u.%02u payload=%u KiB/s wall=%llu us\n",
           tx_fps100 / 100U, tx_fps100 % 100U, e2e_fps100 / 100U, e2e_fps100 % 100U,
           kib_s, (unsigned long long)wall_us);
    return 0;
}

int lcd_video_bench_run(uint16_t *pixels)
{
    if (pixels == NULL) {
        return -EINVAL;
    }
    printk("[LCD VIDEO] full-screen RGB565 synthetic stream, no FPS cap; not a video decoder or panel Hz test\n");
    printk("[LCD VIDEO] area=%ux%u warmup=%u measured=%u\n",
           DISP_HOR_RES, DISP_VER_RES, CONFIG_LCD_BENCH_WARMUP_FRAMES, CONFIG_LCD_BENCH_FRAMES);
    printk("[LCD VIDEO] mode=%s\n", IS_ENABLED(CONFIG_LCD_VIDEO_TX_ONLY) ?
           "TX_ONLY: prepared image, FPS updated between rounds" : "RENDER_AND_TX");
    uint32_t sequence = 0, round = 0;
    struct video_fps fps = {0};
    do {
        printk("[LCD VIDEO] round=%u\n", ++round);
        int ret = video_round(pixels, &sequence, &fps);
        if (ret < 0) {
            return ret;
        }
    } while (IS_ENABLED(CONFIG_LCD_BENCH_REPEAT));
    return 0;
}
