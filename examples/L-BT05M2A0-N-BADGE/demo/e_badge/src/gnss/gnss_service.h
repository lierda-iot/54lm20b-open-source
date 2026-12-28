#pragma once
#include <stdbool.h>
#include <stdint.h>

enum gnss_state { GNSS_STARTING, GNSS_SEARCHING, GNSS_FIXED, GNSS_LOST, GNSS_NO_DATA, GNSS_ERROR };
struct gnss_view {
    enum gnss_state state;
    int32_t lat, lon;
    bool has_position;
    uint8_t bars;
};

void gnss_service_open(uint32_t now);
void gnss_service_close(void);
const struct gnss_view *gnss_service_poll(uint32_t now);
void gnss_format_coordinate(char out[24], int32_t e7, bool latitude);
