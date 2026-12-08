/* Synchronous LCD animation/benchmarks; built when the watch is disabled. */
#include <errno.h>
#include <stdint.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include "lcd_board.h"
#include "lcd_animation.h"
#include "lcd_video_bench.h"
#include "user_main.h"
#include "liot_log.h"

BUILD_ASSERT(IS_ENABLED(CONFIG_TIMER_HAS_64BIT_CYCLE_COUNTER),
             "LCD benchmark requires a 64-bit hardware cycle counter");
BUILD_ASSERT(DISP_HOR_RES >= 120 && DISP_VER_RES >= 120,
             "LCD benchmark requires at least a 120x120 display");

/* Shared numeric RGB565 frame. Each mode defines its own timing interval. */
static uint16_t frame[DISP_HOR_RES * DISP_VER_RES] __aligned(4);
static const uint16_t colors[] = {0xF800, 0x07E0, 0x001F, 0xFFFF, 0x0000};

struct bench_case
{
    const char *name;
    liot_lcd_area_t area;
    bool solid;
};

static const struct bench_case cases[] = {
    {"solid_full", {0, 0, DISP_HOR_RES - 1, DISP_VER_RES - 1}, true},
    {"pixels_full", {0, 0, DISP_HOR_RES - 1, DISP_VER_RES - 1}, false},
    {"pixels_120x120",
     {(DISP_HOR_RES - 120) / 2, (DISP_VER_RES - 120) / 2, (DISP_HOR_RES - 120) / 2 + 119,
      (DISP_VER_RES - 120) / 2 + 119},
     false},
};

static void prepare_pixels(uint32_t width, uint32_t height)
{
    for (uint32_t y = 0; y < height; ++y)
    {
        for (uint32_t x = 0; x < width; ++x)
        {
            frame[y * width + x] = ((x / 16U) ^ (y / 16U)) & 1U ? 0xFFE0 : 0x001F;
        }
    }
}

static int write_frame(const struct bench_case *test, uint32_t index)
{
    if (test->solid)
    {
        return liot_lcd_clear_screen(board_lcd, colors[index % ARRAY_SIZE(colors)]);
    }
    return liot_lcd_write_area(board_lcd, &test->area, frame, 0, false);
}

static int run_case(const struct bench_case *test)
{
    uint32_t width = test->area.x2 - test->area.x1 + 1U;
    uint32_t height = test->area.y2 - test->area.y1 + 1U;
    uint32_t frame_bytes = width * height * sizeof(uint16_t);
    uint64_t total_cycles = 0;
    uint64_t min_cycles = UINT64_MAX;
    uint64_t max_cycles = 0;

    int ret = liot_lcd_clear_screen(board_lcd, 0x0000);
    if (ret < 0)
    {
        printk("[LCD BENCH] %s clear failed: %d\n", test->name, ret);
        return ret;
    }
    if (!test->solid)
    {
        prepare_pixels(width, height);
    }
    printk("[LCD BENCH] %s area=%ux%u bytes/frame=%u warmup=%u\n", test->name, width, height,
           frame_bytes, CONFIG_LCD_BENCH_WARMUP_FRAMES);

    for (uint32_t i = 0; i < CONFIG_LCD_BENCH_WARMUP_FRAMES; ++i)
    {
        ret = write_frame(test, i);
        if (ret < 0)
        {
            printk("[LCD BENCH] %s warmup failed: %d\n", test->name, ret);
            return ret;
        }
    }

    /* No logging or image generation between these two timestamps. */
    uint64_t wall_start = k_cycle_get_64();
    for (uint32_t i = 0; i < CONFIG_LCD_BENCH_FRAMES; ++i)
    {
        uint64_t start = k_cycle_get_64();
        ret = write_frame(test, i);
        uint64_t elapsed = k_cycle_get_64() - start;
        if (ret < 0)
        {
            /* Never include incomplete writes in a successful throughput result. */
            printk("[LCD BENCH] %s ABORT: completed=%u failed_frame=%u error=%d\n", test->name, i,
                   i + 1U, ret);
            return ret;
        }
        total_cycles += elapsed;
        min_cycles = MIN(min_cycles, elapsed);
        max_cycles = MAX(max_cycles, elapsed);
    }
    uint64_t wall_us = k_cyc_to_us_floor64(k_cycle_get_64() - wall_start);
    uint64_t api_us = k_cyc_to_us_floor64(total_cycles);
    if (api_us == 0 || wall_us == 0)
    {
        printk("[LCD BENCH] invalid timer measurement\n");
        return -ERANGE;
    }

    uint32_t api_fps100 = (uint64_t)CONFIG_LCD_BENCH_FRAMES * 100000000ULL / api_us;
    uint32_t wall_fps100 = (uint64_t)CONFIG_LCD_BENCH_FRAMES * 100000000ULL / wall_us;
    uint32_t payload_kib_s =
        (uint64_t)frame_bytes * CONFIG_LCD_BENCH_FRAMES * 1000000ULL / wall_us / 1024U;

    printk("[LCD BENCH] %s frames=%u errors=0 avg=%llu us min=%llu us max=%llu us\n", test->name,
           CONFIG_LCD_BENCH_FRAMES, (unsigned long long)(api_us / CONFIG_LCD_BENCH_FRAMES),
           (unsigned long long)k_cyc_to_us_floor64(min_cycles),
           (unsigned long long)k_cyc_to_us_floor64(max_cycles));
    printk("[LCD BENCH] api_fps=%u.%02u wall_fps=%u.%02u payload=%u KiB/s wall=%llu us\n",
           api_fps100 / 100U, api_fps100 % 100U, wall_fps100 / 100U, wall_fps100 % 100U,
           payload_kib_s, (unsigned long long)wall_us);
    return 0;
}

int user_main(void)
{
    (void)lcd_board_log_init();
    LIOT_LOG_INF("demo_lcd", "boot: LCD-only mode=%s",
                 IS_ENABLED(CONFIG_LCD_VIDEO_BENCH)      ? "video benchmark"
                 : IS_ENABLED(CONFIG_LCD_DEMO_ANIMATION) ? "animation"
                                                         : "static benchmark");
    printk("badge_lcd: GC9B72 %ux%u RGB565, requested_sQSPI=%u Hz\n", DISP_HOR_RES, DISP_VER_RES,
           board_lcd_requested_frequency());

    int ret = board_lcd_init();
    if (ret < 0)
    {
        printk("[LCD BENCH] display init failed: %d\n", ret);
        return ret;
    }

    if (IS_ENABLED(CONFIG_BADGE_LCD_STARTUP_COLORS))
    {
        printk("[BADGE LCD] startup color check: red green blue white black\n");
        for (size_t i = 0; i < ARRAY_SIZE(colors); ++i)
        {
            ret = liot_lcd_clear_screen(board_lcd, colors[i]);
            if (ret < 0)
            {
                (void)liot_lcd_close(board_lcd);
                board_lcd = NULL;
                printk("[BADGE LCD] startup color failed: %d\n", ret);
                return ret;
            }
            k_msleep(250);
        }
    }

    if (IS_ENABLED(CONFIG_LCD_VIDEO_BENCH))
    {
        ret = lcd_video_bench_run(frame);
        if (ret < 0)
        {
            LIOT_LOG_ERR("demo_lcd", "video benchmark stopped: %d", ret);
        }
        return ret;
    }
    if (IS_ENABLED(CONFIG_LCD_DEMO_ANIMATION))
    {
        ret = lcd_animation_run(frame);
        if (ret < 0)
        {
            LIOT_LOG_ERR("demo_lcd", "animation stopped: %d", ret);
        }
        return ret;
    }
    printk("[LCD BENCH] writes/s, not panel scan Hz; frames/case=%u\n", CONFIG_LCD_BENCH_FRAMES);

    uint32_t round = 0;
    do
    {
        printk("[LCD BENCH] round=%u\n", ++round);
        for (size_t i = 0; i < ARRAY_SIZE(cases); ++i)
        {
            ret = run_case(&cases[i]);
            if (ret < 0)
            {
                printk("[LCD BENCH] stopped on error; no further cases will run\n");
                return ret;
            }
        }
        printk("[LCD BENCH] round complete\n");
        if (IS_ENABLED(CONFIG_LCD_BENCH_REPEAT))
        {
            k_msleep(2000);
        }
    } while (IS_ENABLED(CONFIG_LCD_BENCH_REPEAT));
    return 0;
}
