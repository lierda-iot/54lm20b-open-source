#include "nine_point.h"
#include <string.h>

const struct nine_point nine_targets[NINE_POINT_COUNT] = {
    {90,90}, {180,90}, {270,90},
    {90,180}, {180,180}, {270,180},
    {90,270}, {180,270}, {270,270},
};
void nine_init(struct nine_test *test, struct nine_limits limits)
{
    memset(test, 0, sizeof(*test));
    test->limits = limits;
}
void nine_cancel(struct nine_test *test)
{
    test->down = false;
}
enum nine_event nine_feed(struct nine_test *t, bool pressed, int16_t x,
                          int16_t y, uint32_t now_ms)
{
    if (t->index >= NINE_POINT_COUNT) return NINE_NONE;
    if (pressed) {
        if (!t->down) {
            t->down = true; t->invalid = false;
            t->started_ms = now_ms;
            t->samples = 0; t->sum_x = t->sum_y = 0;
            t->min_x = t->max_x = x; t->min_y = t->max_y = y;
        }
        if (x < 0 || x >= 360 || y < 0 || y >= 360) {
            t->invalid = true;
            return NINE_NONE;
        }
        if (x < t->min_x) t->min_x = x;
        if (x > t->max_x) t->max_x = x;
        if (y < t->min_y) t->min_y = y;
        if (y > t->max_y) t->max_y = y;
        /* Bound sums even when a finger remains down indefinitely. */
        if (t->samples < 1024) {
            t->sum_x += x; t->sum_y += y; ++t->samples;
        }
        return NINE_NONE;
    }
    if (!t->down) return NINE_NONE;
    t->down = false;
    t->last = (struct nine_result){
        .samples = t->samples, .duration_ms = now_ms - t->started_ms,
    };
    if (t->invalid || !t->samples) return NINE_INVALID;
    struct nine_result *r = &t->last;
    r->point.x = (t->sum_x + t->samples / 2) / t->samples;
    r->point.y = (t->sum_y + t->samples / 2) / t->samples;
    r->dx = r->point.x - nine_targets[t->index].x;
    r->dy = r->point.y - nine_targets[t->index].y;
    r->span_x = t->max_x - t->min_x;
    r->span_y = t->max_y - t->min_y;
    if (r->duration_ms < t->limits.hold_ms || r->samples < 3) return NINE_SHORT;
    if (r->span_x > t->limits.jitter || r->span_y > t->limits.jitter) return NINE_UNSTABLE;
    int32_t distance = (int32_t)r->dx * r->dx + (int32_t)r->dy * r->dy;
    if (distance > (int32_t)t->limits.tolerance * t->limits.tolerance) return NINE_MISS;
    t->results[t->index++] = *r;
    return NINE_PASS;
}
