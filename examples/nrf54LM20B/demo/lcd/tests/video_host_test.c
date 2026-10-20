#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "../demo_lcd.c"
#include "../lcd_video_bench.c"

static uint64_t now_us;
static unsigned writes, fail_at;
static uint32_t previous_hash;
static uint64_t transfer_us;
static uint32_t overlay_hash[6];
static char output[4096];
static size_t output_size;

static void assert_small_color_step(uint16_t a, uint16_t b)
{
    const unsigned shifts[] = {11, 5, 0};
    const unsigned masks[] = {31, 63, 31};
    for (size_t i = 0; i < 3; ++i) {
        int delta = (int)((a >> shifts[i]) & masks[i]) - (int)((b >> shifts[i]) & masks[i]);
        assert(delta >= -1 && delta <= 1);
    }
}

uint64_t k_cycle_get_64(void)
{
    uint64_t result = now_us;
    now_us += 100; /* Deterministic generation/timestamp cost. */
    return result;
}

int printk(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int count = vsnprintf(output + output_size, sizeof(output) - output_size, format, args);
    va_end(args);
    assert(count >= 0 && (size_t)count < sizeof(output) - output_size);
    output_size += count;
    return count;
}

int gc9b72_init(void) { return 0; }
uint32_t gc9b72_get_configured_frequency(void) { return 32000000; }
int lcd_animation_run(uint16_t *pixels)
{
    (void)pixels;
    assert(!"video mode must take priority over animation");
    return -EIO;
}
int gc9b72_fill(uint16_t color) { (void)color; assert(!"solid shortcut is forbidden"); return -EIO; }
int gc9b72_write_area(const struct gc9b72_area *area, const uint16_t *pixels,
                      uint16_t solid, bool swap)
{
    assert(area->x1 == 0 && area->y1 == 0 && area->x2 == 359 && area->y2 == 359);
    assert(pixels == frame && solid == 0 && !swap);
    uint32_t hash = 2166136261U;
    bool seen[65536] = {0};
    unsigned colors_seen = 0;
    for (size_t i = 0; i < ARRAY_SIZE(frame); ++i) {
        hash = (hash ^ pixels[i]) * 16777619U;
        if (!seen[pixels[i]]) { seen[pixels[i]] = true; ++colors_seen; }
    }
    assert(colors_seen > 128); /* Soft RGB565 gradients still contain many colors. */
    if (writes) {
        if (IS_ENABLED(CONFIG_LCD_VIDEO_TX_ONLY)) { assert(hash == previous_hash); }
        else { assert(hash != previous_hash); }
    }
    previous_hash = hash;
    uint32_t label_hash = 2166136261U;
    for (int y = 42; y < 68; ++y) {
        for (int x = 132; x < 228; ++x) {
            label_hash = (label_hash ^ pixels[y * DISP_HOR_RES + x]) * 16777619U;
        }
    }
    if (writes < ARRAY_SIZE(overlay_hash)) { overlay_hash[writes] = label_hash; }
    ++writes;
    now_us += transfer_us;
    return writes == fail_at ? -EIO : 0;
}

static void reset(void)
{
    now_us = UINT32_MAX - 2000ULL; /* Exercise the 32-bit timer boundary. */
    writes = fail_at = previous_hash = 0;
    transfer_us = 1000;
    memset(overlay_hash, 0, sizeof(overlay_hash));
    output_size = 0;
    output[0] = '\0';
}

int main(void)
{
    /* Check spatial continuity and the temporal wrap points, including the
     * uint32 sequence rollover. Bright white/primary flashes are not allowed. */
    static uint16_t before[DISP_HOR_RES * DISP_VER_RES];
    const uint32_t boundaries[] = {0, 127, 128, 255, 256, 511, 512, UINT32_MAX};
    for (size_t n = 0; n < ARRAY_SIZE(boundaries); ++n) {
        render_video_frame(before, boundaries[n]);
        render_video_frame(frame, boundaries[n] + 1U);
        for (size_t i = 0; i < ARRAY_SIZE(frame); ++i) {
            assert_small_color_step(before[i], frame[i]);
            assert((frame[i] >> 11) <= 15 && ((frame[i] >> 5) & 63) <= 34 && (frame[i] & 31) <= 20);
            if (i % DISP_HOR_RES) { assert_small_color_step(frame[i - 1], frame[i]); }
            if (i >= DISP_HOR_RES) { assert_small_color_step(frame[i - DISP_HOR_RES], frame[i]); }
        }
    }
    reset();
    assert(user_main() == 0); /* Verify the enabled macro selects this mode. */
    assert(writes == 6); /* Two warmups, four measured frames. */
    if (IS_ENABLED(CONFIG_LCD_VIDEO_TX_ONLY)) {
        assert(strstr(output, "mode=TX_ONLY"));
        assert(strstr(output, "render_avg=0 us"));
        assert(strstr(output, "frame_avg=1100 us"));
        assert(strstr(output, "tx_fps=909.09 e2e_fps=816.32"));
        assert(strstr(output, "wall=4900 us"));
    } else {
        assert(strstr(output, "frames=4 errors=0 bytes/frame=259200 render_avg=100 us"));
        assert(strstr(output, "frame_avg=1200 us frame_min=1200 us frame_max=1200 us"));
        assert(strstr(output, "tx_fps=909.09 e2e_fps=754.71"));
        assert(strstr(output, "wall=5300 us")); /* Includes loop overhead; no FPS cap. */
    }
    assert(strstr(output, "tx_avg=1100 us tx_min=1100 us tx_max=1100 us"));
    assert(!strstr(output, "[LCD BENCH]") && !strstr(output, "[LCD ANIM]"));

    reset();
    transfer_us = 600000; /* Force a real one-second measurement window. */
    struct video_fps fps = {0};
    uint32_t sequence = 0;
    assert(video_round(frame, &sequence, &fps) == 0);
    assert(writes == 6 && fps.ready && fps.hundredths == 166);
    /* Warmup and first two measured images say --.--; later images display
     * actual throughput (~1.66), independent of the configured 60 FPS. */
    assert(overlay_hash[0] == overlay_hash[3]);
    if (IS_ENABLED(CONFIG_LCD_VIDEO_TX_ONLY)) {
        assert(overlay_hash[3] == overlay_hash[4]);
        assert(sequence == 0); /* No per-frame image generation. */
    } else {
        assert(overlay_hash[3] != overlay_hash[4]);
    }
    assert(overlay_hash[4] == overlay_hash[5]);

    reset();
    fail_at = 4;
    assert(lcd_video_bench_run(frame) == -EIO && writes == 4);
    assert(strstr(output, "ABORT: completed=1 failed_frame=2 error=-5"));
    assert(!strstr(output, "tx_fps="));
    reset();
    fail_at = 1;
    assert(lcd_video_bench_run(frame) == -EIO && writes == 1);
    assert(strstr(output, "warmup failed") && !strstr(output, "tx_fps="));
    assert(lcd_video_bench_run(NULL) == -EINVAL);
    puts("PASS: soft gradients, measured FPS overlay, full images, timing and errors");
    return 0;
}
