/* Receive-only C1161W transport. Do not issue vendor-specific commands. */
#include "liot_gnss.h"
#include "liot_gnss_port.h"
#include "nmea_parser.h"
#include <errno.h>

static char line[NMEA_CAPACITY];
static size_t used;
static uint32_t lost, rx_bytes;
static liot_gnss_trace_fn trace;

void liot_gnss_set_trace(liot_gnss_trace_fn fn)
{
    trace = fn;
}

bool liot_gnss_tx_enabled(void)
{
    return liot_gnss_port_tx_enabled();
}

int liot_gnss_write(const uint8_t *data, size_t size)
{
    if (!data || !size) return -EINVAL;
    int rc = liot_gnss_port_write(data, size);
    if (!rc && trace) trace(LIOT_GNSS_TX, data, size);
    return rc;
}

int liot_gnss_open(uint32_t baud)
{
    used = lost = rx_bytes = 0;
    return liot_gnss_port_open(baud);
}

void liot_gnss_close(void)
{
    liot_gnss_port_close();
    used = 0;
}

uint32_t liot_gnss_rx_bytes(void)
{
    return rx_bytes;
}

uint32_t liot_gnss_overruns(void)
{
    return liot_gnss_port_overruns();
}

void liot_gnss_poll(liot_gnss_callback callback)
{
    if (!callback) return;
    /* Bound work per UI loop even with continuous garbage on RX. */
    uint8_t bytes[64];
    for (unsigned block = 0; block < 8; ++block) {
        size_t n = liot_gnss_port_read(bytes, sizeof(bytes));
        rx_bytes += n;
        if (n && trace) trace(LIOT_GNSS_RX, bytes, n);
        uint32_t count = liot_gnss_overruns();
        if (lost != count) {
            used = 0;
            lost = count;
        }
        for (size_t i = 0; i < n; ++i) {
            uint8_t c = bytes[i];
            if (c == '$') {
                used = 0;
                line[used++] = '$';
            } else if (!used) {
                continue;
            } else if (c == '\r' || c == '\n') {
                struct liot_gnss_event event;
                line[used] = 0;
                used = 0;
                if (nmea_parse(line, &event)) callback(&event, line);
            } else if (c < 32 || c > 126 || used >= sizeof(line) - 1) {
                used = 0;
            } else {
                line[used++] = c;
            }
        }
        if (n < sizeof(bytes)) break;
    }
}
