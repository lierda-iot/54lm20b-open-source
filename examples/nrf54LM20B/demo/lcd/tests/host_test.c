/* Exercise the real benchmark with a deterministic timer and display doubles. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "../demo_lcd.c"

static uint64_t now_us;
static unsigned writes, fail_at;
static char output[4096];
static size_t output_size;
static const struct bench_case *active;

uint64_t k_cycle_get_64(void)
{
    uint64_t value = now_us;
    now_us += 10; /* Measurable loop/timestamp overhead outside each write. */
    return value;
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

static int transfer(void)
{
    ++writes;
    now_us += 1000;
    return writes == fail_at ? -EIO : 0;
}

int gc9b72_fill(uint16_t color)
{
    (void)color;
    return transfer();
}

int gc9b72_write_area(const struct gc9b72_area *area, const uint16_t *pixels,
                      uint16_t solid_rgb565, bool swap_bytes)
{
    assert(active != NULL && !active->solid);
    assert(memcmp(area, &active->area, sizeof(*area)) == 0);
    assert(pixels == frame && !swap_bytes && solid_rgb565 == 0);
    return transfer();
}

int gc9b72_init(void) { return 0; }
uint32_t gc9b72_get_configured_frequency(void) { return 32000000; }

static void reset(const struct bench_case *test)
{
    /* The measured case crosses the 32-bit microsecond boundary. */
    now_us = UINT32_MAX - 4000ULL;
    writes = fail_at = 0;
    output_size = 0;
    output[0] = '\0';
    active = test;
}

int main(void)
{
    reset(&cases[0]);
    assert(run_case(active) == 0);
    assert(writes == 7); /* clear + two warmups + four measured writes */
    assert(strstr(output, "frames=4 errors=0 avg=1010 us min=1010 us max=1010 us"));
    assert(strstr(output, "api_fps=990.09 wall_fps=977.99"));
    assert(strstr(output, "wall=4090 us"));

    reset(&cases[1]);
    assert(run_case(active) == 0);
    assert(writes == 7 && strstr(output, "area=360x360 bytes/frame=259200"));

    reset(&cases[2]);
    assert(run_case(active) == 0);
    assert(writes == 7 && strstr(output, "area=120x120 bytes/frame=28800"));

    reset(&cases[0]);
    fail_at = 5; /* Second measured write fails. */
    assert(run_case(active) == -EIO);
    assert(writes == 5);
    assert(strstr(output, "ABORT: completed=1 failed_frame=2 error=-5"));
    assert(!strstr(output, "api_fps="));

    reset(&cases[0]);
    fail_at = 2;
    assert(run_case(active) == -EIO);
    assert(writes == 2 && strstr(output, "warmup failed"));
    assert(!strstr(output, "api_fps="));

    puts("PASS: benchmark timing, warmup exclusion, sustained rate, areas and error abort");
    return 0;
}
