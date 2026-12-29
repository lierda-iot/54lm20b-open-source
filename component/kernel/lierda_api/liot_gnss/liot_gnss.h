#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum liot_gnss_type { LIOT_GGA, LIOT_RMC, LIOT_GSV, LIOT_GSA };

struct liot_gnss_event {
    enum liot_gnss_type type;
    bool fix;
    int32_t latitude_e7, longitude_e7;
    uint8_t satellites; /* GGA: in use. GSV: visible for this talker. */
    uint16_t talker;
    uint8_t pages, page, cn0[4];
    char indicator; /* GGA quality digit, RMC A/V, or GSA fix type digit. */
};

/* Single consumer. Callback arguments are valid only during the call. */
typedef void (*liot_gnss_callback)(const struct liot_gnss_event *event, const char *line);
/* Optional byte trace, synchronous in the caller's thread, never in the ISR. */
enum liot_gnss_direction { LIOT_GNSS_RX, LIOT_GNSS_TX };
typedef void (*liot_gnss_trace_fn)(enum liot_gnss_direction direction,
                                   const uint8_t *data, size_t size);
void liot_gnss_set_trace(liot_gnss_trace_fn trace);
/* No automatic commands. A disconnected TX pin returns -ENOTSUP. */
int liot_gnss_write(const uint8_t *data, size_t size);
bool liot_gnss_tx_enabled(void);
int liot_gnss_open(uint32_t baud);
void liot_gnss_close(void);
void liot_gnss_poll(liot_gnss_callback callback);
/* Counters for the currently configured baud rate. */
uint32_t liot_gnss_rx_bytes(void);
uint32_t liot_gnss_overruns(void);
