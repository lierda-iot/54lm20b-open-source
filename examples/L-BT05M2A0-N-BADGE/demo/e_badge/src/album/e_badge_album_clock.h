#ifndef E_BADGE_ALBUM_CLOCK_H
#define E_BADGE_ALBUM_CLOCK_H
#include <stdint.h>
#include <stdbool.h>
/* Absolute presentation times: decode/transfer time is not added to every
 * frame's delay. The first physical refresh start anchors the viewing session. */
struct eb_album_clock { int64_t next_ms; bool started; };
static inline int64_t eb_album_clock_publish(struct eb_album_clock *clock, int64_t now, uint32_t delay)
{
    if (!clock->started) { return now; }
    int64_t due = clock->next_ms;
    clock->next_ms += delay;
    return due;
}
static inline void eb_album_clock_present(struct eb_album_clock *clock, int64_t now, uint32_t delay)
{
    if (!clock->started) { clock->next_ms = now + delay; clock->started = true; }
}
#endif
