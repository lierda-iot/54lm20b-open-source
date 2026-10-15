#ifndef WATCH_CLOCK_H
#define WATCH_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

struct watch_datetime {
    uint16_t year;
    uint8_t month, day, hour, minute, second;
    uint8_t weekday; /* Output only: Sunday=0. All fields are local civil time. */
};

/* UI thread only. No RTC, timezone conversion or reboot persistence yet. */
bool watch_clock_set(const struct watch_datetime *value);
bool watch_clock_get(struct watch_datetime *value);

#endif
