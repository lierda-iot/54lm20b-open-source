#ifndef BADGE_NINE_POINT_H
#define BADGE_NINE_POINT_H
#include <stdbool.h>
#include <stdint.h>
#define NINE_POINT_COUNT 9U
struct nine_point { int16_t x, y; };
struct nine_result {
    struct nine_point point;
    int16_t dx, dy;
    uint16_t span_x, span_y, samples;
    uint32_t duration_ms;
};
struct nine_limits { uint16_t tolerance, jitter, hold_ms; };
enum nine_event { NINE_NONE, NINE_PASS, NINE_MISS, NINE_UNSTABLE, NINE_SHORT, NINE_INVALID };
struct nine_test {
    struct nine_limits limits;
    struct nine_result results[NINE_POINT_COUNT], last;
    unsigned index;
    bool down, invalid;
    uint32_t started_ms;
    int32_t sum_x, sum_y;
    int16_t min_x, max_x, min_y, max_y;
    uint16_t samples;
};
extern const struct nine_point nine_targets[NINE_POINT_COUNT];
void nine_init(struct nine_test *test, struct nine_limits limits);
/* Abort an interrupted contact without recording a result. */
void nine_cancel(struct nine_test *test);
/* Feed each logical input sample on the single UI thread. One press/release
 * produces at most one result; failed attempts retain the current target.
 * Times use a wrapping uint32 millisecond monotonic clock. */
enum nine_event nine_feed(struct nine_test *test, bool pressed, int16_t x,
                          int16_t y, uint32_t now_ms);
#endif
