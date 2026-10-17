#include "opensdk/watch_clock.h"

#include <zephyr/kernel.h>

static bool initialized;
static uint32_t base_days;
static uint32_t base_seconds;
static int64_t set_at_ms;

static bool leap(unsigned year)
{
    return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

static unsigned month_days(unsigned year, unsigned month)
{
    static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return days[month - 1] + (month == 2 && leap(year));
}

bool watch_clock_set(const struct watch_datetime *value)
{
    if (!value || value->year < 2000 || value->year > 2399 ||
        value->month < 1 || value->month > 12 || value->day < 1 ||
        value->day > month_days(value->year, value->month) ||
        value->hour > 23 || value->minute > 59 || value->second > 59) {
        return false;
    }
    uint32_t days = 0;
    for (unsigned year = 2000; year < value->year; ++year) {
        days += leap(year) ? 366 : 365;
    }
    for (unsigned month = 1; month < value->month; ++month) {
        days += month_days(value->year, month);
    }
    base_days = days + value->day - 1;
    base_seconds = value->hour * 3600U + value->minute * 60U + value->second;
    set_at_ms = k_uptime_get();
    initialized = true;
    return true;
}

bool watch_clock_get(struct watch_datetime *value)
{
    if (!initialized || !value) {
        return false;
    }
    uint64_t seconds = base_seconds + (uint64_t)(k_uptime_get() - set_at_ms) / 1000U;
    uint32_t days = base_days + seconds / 86400U;
    value->weekday = (days + 6) % 7; /* 2000-01-01 was Saturday. */
    value->hour = seconds % 86400U / 3600U;
    value->minute = seconds % 3600U / 60U;
    value->second = seconds % 60U;
    unsigned year = 2000, month = 1;
    while (days >= (leap(year) ? 366U : 365U)) {
        days -= leap(year) ? 366 : 365;
        ++year;
    }
    while (days >= month_days(year, month)) {
        days -= month_days(year, month);
        ++month;
    }
    value->year = year;
    value->month = month;
    value->day = days + 1;
    return true;
}
