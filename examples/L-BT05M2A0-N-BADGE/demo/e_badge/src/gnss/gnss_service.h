#pragma once
#include <stdbool.h>
#include <stdint.h>

enum gnss_state { GNSS_STARTING, GNSS_SEARCHING, GNSS_FIXED, GNSS_LOST, GNSS_NO_DATA, GNSS_ERROR };

struct gnss_diagnostics {
    uint32_t overruns;
    uint8_t cn0[4], used;
    char quality, rmc, gsa; /* '-' when unavailable or stale. */
};

/* Complete, NUL-separated UART RX lines in arrival order, before NMEA validation. */
struct gnss_debug {
    struct gnss_diagnostics diagnostics;
    const char *lines;
    uint16_t size;
    uint32_t revision, baud;
    int16_t visible[4]; /* GPS, BeiDou, GLONASS, Galileo. -1 means unavailable. */
    bool paused, idle;
};
const struct gnss_debug *gnss_debug_get(void);
/* Caller owns the buffer until gnss_service_close(). */
void gnss_debug_attach(char *storage, uint16_t capacity);
void gnss_debug_pause(bool pause);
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
