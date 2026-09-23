#ifndef APP_TIME_H
#define APP_TIME_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t year;
    uint8_t  month;
    uint8_t  day;
    uint8_t  tm_hour;
    uint8_t  tm_min;
    uint8_t  tm_sec;
    uint8_t  week;
} liot_rtc_time_s;

bool app_time_get_rtc_display(liot_rtc_time_s *tm);

#endif