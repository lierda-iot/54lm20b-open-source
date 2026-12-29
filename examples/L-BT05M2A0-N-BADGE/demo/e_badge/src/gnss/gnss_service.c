#include "gnss_service.h"
#include "liot_gnss.h"
#include <stdio.h>
#include <string.h>
#ifdef __ZEPHYR__
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(badge_gnss, LOG_LEVEL_INF);
#else
#define LOG_INF(...) ((void)0)
#define LOG_WRN(...) ((void)0)
#endif

/* First try the 115200 8N1 setting used in the CC1161W CAT1 demo. */
static const uint32_t rates[] = {115200, 9600, 38400, 57600, 19200, 4800};
enum { PROBE_MS = 3000, FIX_MS = 3500, SILENCE_MS = 8000, GSV_MS = 10000 };
static struct {
    struct gnss_view view;
    uint32_t now, started, last_rx, last_fix, last_log, last_gsv, burst_start;
    uint32_t lines, last_gga, last_rmc, gsa_start;
    struct gnss_diagnostics diag;
    uint8_t rate;
    bool active, opened, locked, no_data;
    struct {
        uint16_t talker;
        uint8_t page, pages, best[4];
        uint32_t start;
    } group;
    uint8_t burst[4];
} s;

static struct gnss_debug debug;
static char *history;
static uint16_t capacity;
static uint32_t gsv_time[4];

const struct gnss_debug *gnss_debug_get(void)
{
    return &debug;
}

static void reset_debug(void)
{
    debug.size = 0;
    debug.baud = rates[s.rate];
    debug.idle = true;
    for (int i = 0; i < 4; ++i) debug.visible[i] = -1;
    ++debug.revision;
}

void gnss_debug_attach(char *storage, uint16_t size)
{
    history = storage;
    capacity = size;
    debug.lines = storage;
    reset_debug();
}

void gnss_debug_pause(bool pause)
{
    if (debug.paused == pause) return;
    debug.paused = pause;
    if (!pause) reset_debug();
    ++debug.revision;
}

static void remember(const char *line, size_t length)
{
    if (debug.paused || !history || length + 1 > capacity) return;
    size_t skip = 0;
    while (debug.size - skip + length + 1 > capacity)
        skip += strlen(history + skip) + 1;
    if (skip) {
        debug.size -= skip;
        memmove(history, history + skip, debug.size);
    }
    memcpy(history + debug.size, line, length + 1);
    debug.size += length + 1;
    debug.idle = false;
    ++debug.revision;
}

/* Preserve lines across UART reads, not across baud changes or page visits.
 * Leave room for the timestamp and module prefix in the RTT line buffer. */
struct trace_line {
    char text[129];
    size_t used;
};
static struct trace_line rx;
static uint32_t last_byte, tx_bytes;

static void flush_trace(struct trace_line *line, enum liot_gnss_direction direction)
{
    if (!line->used) return;
    line->text[line->used] = 0;
    if (direction == LIOT_GNSS_RX) remember(line->text, line->used);
#ifdef CONFIG_E_BADGE_GNSS_RAW_LOG
    if (direction == LIOT_GNSS_TX) LOG_INF("TX %s", line->text);
    else LOG_INF("RX %s", line->text);
#endif
    line->used = 0;
}

static void uart_trace(enum liot_gnss_direction direction, const uint8_t *data, size_t size)
{
    static const char hex[] = "0123456789ABCDEF";
    struct trace_line tx;
    tx.used = 0;
    struct trace_line *line = direction == LIOT_GNSS_RX ? &rx : &tx;
    if (direction == LIOT_GNSS_RX) last_byte = s.now;
    else tx_bytes += size;
    for (size_t i = 0; i < size; ++i) {
        uint8_t c = data[i];
        if (c == '\r' || c == '\n') {
            flush_trace(line, direction);
            continue;
        }
        bool printable = c >= 32 && c <= 126;
        if (line->used + (printable ? 1 : 4) >= sizeof(line->text))
            flush_trace(line, direction);
        if (printable) {
            line->text[line->used++] = c;
        } else {
            line->text[line->used++] = '\\';
            line->text[line->used++] = 'x';
            line->text[line->used++] = hex[c >> 4];
            line->text[line->used++] = hex[c & 15];
        }
    }
    if (direction == LIOT_GNSS_TX) flush_trace(line, direction);
}

void gnss_format_coordinate(char out[24], int32_t e7, bool latitude)
{
    /* Round once before splitting to carry 59.5 seconds into the next minute. */
    int64_t value = e7;
    unsigned seconds = (unsigned)(((value < 0 ? -value : value) * 3600 + 5000000) / 10000000);
    char hemisphere = latitude ? (e7 < 0 ? 'S' : 'N') : (e7 < 0 ? 'W' : 'E');
    snprintf(out, 24, "%c %02u° %02u′ %02u″", hemisphere, seconds / 3600,
             seconds / 60 % 60, seconds % 60);
}

static void insert(uint8_t best[4], uint8_t value)
{
    for (int i = 0; i < 4; ++i) {
        if (value <= best[i]) continue;
        uint8_t tmp = best[i];
        best[i] = value;
        value = tmp;
    }
}

static void signal_update(const struct liot_gnss_event *e)
{
    /* Only publish a complete, ordered GSV group. Merge nearby talker bursts. */
    if (e->page == 1) {
        memset(&s.group, 0, sizeof(s.group));
        s.group.start = s.now;
        s.group.talker = e->talker;
        s.group.pages = e->pages;
    }
    if (e->talker != s.group.talker || e->pages != s.group.pages ||
        e->page != s.group.page + 1 || s.now - s.group.start > 1500) return;
    s.group.page = e->page;
    for (int i = 0; i < 4; ++i) insert(s.group.best, e->cn0[i]);
    if (e->page != e->pages) return;
    if (!s.view.bars || s.now - s.burst_start >= 750) {
        memset(s.burst, 0, sizeof(s.burst));
        s.burst_start = s.now;
    }
    for (int i = 0; i < 4; ++i) insert(s.burst, s.group.best[i]);
    unsigned sum = 0, n = 0;
    for (int i = 0; i < 4 && s.burst[i]; ++i) {
        sum += s.burst[i];
        ++n;
    }
    s.view.bars = !n ? 0 : sum < 25*n ? 1 : sum < 35*n ? 2 : 3;
    s.last_gsv = s.now;
}

static void received(const struct liot_gnss_event *e, const char *line)
{
    if (e->type == LIOT_GSA) {
        /* A multi-GNSS receiver emits several GSA lines in the same burst. */
        if (s.diag.gsa == '-' || s.now - s.gsa_start >= 750) {
            s.gsa_start = s.now;
            s.diag.gsa = e->indicator;
        } else if (e->indicator > s.diag.gsa) {
            s.diag.gsa = e->indicator;
        }
        return;
    }
    if (!s.locked) LOG_INF("NMEA detected at %u baud", rates[s.rate]);
    s.locked = true;
    s.no_data = false;
    s.last_rx = s.now;
    ++s.lines;
    if (e->type == LIOT_GSV) {
        if (!debug.paused) {
            static const char ids[][3] = {"GP", "GB", "GL", "GA"};
            for (int i = 0; i < 4; ++i) {
                if (!memcmp(line + 1, ids[i], 2) || (i == 1 && !memcmp(line + 1, "BD", 2))) {
                    debug.visible[i] = e->satellites;
                    gsv_time[i] = s.now;
                }
            }
        }
        signal_update(e);
        return;
    }
    if (e->type == LIOT_GGA) {
        s.last_gga = s.now;
        s.diag.quality = e->indicator;
        s.diag.used = e->satellites;
    } else if (e->type == LIOT_RMC) {
        s.last_rmc = s.now;
        s.diag.rmc = e->indicator;
    }
    if (e->fix) {
        s.view.lat = e->latitude_e7;
        s.view.lon = e->longitude_e7;
        s.view.has_position = true;
        s.view.state = GNSS_FIXED;
        s.last_fix = s.now;
    } else {
        s.view.state = s.view.has_position ? GNSS_LOST : GNSS_SEARCHING;
    }
}

static void start_rate(void)
{
    flush_trace(&rx, LIOT_GNSS_RX);
    if (!debug.paused) reset_debug();
    tx_bytes = 0;
    liot_gnss_set_trace(uart_trace);
    s.started = s.now;
    s.locked = false;
    s.group.talker = 0;
    s.view.bars = 0;
    memset(s.burst, 0, sizeof(s.burst));
    s.diag = (struct gnss_diagnostics){.quality = '-', .rmc = '-', .gsa = '-'};
    if (!debug.paused) debug.diagnostics = s.diag;
    s.lines = 0;
    int rc = liot_gnss_open(rates[s.rate]);
    s.opened = rc == 0;
    if (rc) LOG_WRN("UART open at %u failed: %d", rates[s.rate], rc);
#ifdef CONFIG_E_BADGE_GNSS_RAW_LOG
    else LOG_INF("UART23 %u 8N1 RX=on TX=%s", rates[s.rate],
                 liot_gnss_tx_enabled() ? "on" : "disabled");
#endif
}

void gnss_service_close(void)
{
    flush_trace(&rx, LIOT_GNSS_RX);
    liot_gnss_set_trace(NULL);
    history = NULL;
    capacity = 0;
    memset(&debug, 0, sizeof(debug));
    if (s.active) liot_gnss_close();
    memset(&s, 0, sizeof(s));
}

void gnss_service_open(uint32_t now)
{
    gnss_service_close();
    s.active = true;
    s.now = s.last_log = now;
    start_rate();
}

const struct gnss_view *gnss_service_poll(uint32_t now)
{
    if (!s.active) return NULL;
    s.now = now;
    if (s.opened) liot_gnss_poll(received);
    if (rx.used && now - last_byte >= 200) flush_trace(&rx, LIOT_GNSS_RX);
    if (!debug.paused) {
        if (!debug.idle && now - last_byte >= 2500) {
            debug.idle = true;
            ++debug.revision;
        }
        for (int i = 0; i < 4; ++i) {
            if (debug.visible[i] >= 0 && now - gsv_time[i] >= GSV_MS) {
                debug.visible[i] = -1;
                ++debug.revision;
            }
        }
    }
    if (s.locked && now - s.last_rx >= SILENCE_MS) {
        s.no_data = true;
        s.rate = 0;
        start_rate();
    } else if (!s.locked && now - s.started >= PROBE_MS) {
        if (s.opened) {
            LOG_INF("No valid NMEA baud=%u bytes=%u overruns=%u",
                    rates[s.rate], liot_gnss_rx_bytes(), liot_gnss_overruns());
        }
        s.no_data = true;
        s.rate = (s.rate + 1) % (sizeof(rates) / sizeof(rates[0]));
        start_rate();
    }

    if (!s.opened) s.view.state = GNSS_ERROR;
    else if (!s.locked) s.view.state = s.no_data ? GNSS_NO_DATA : GNSS_STARTING;
    else if (s.view.state != GNSS_FIXED || now - s.last_fix >= FIX_MS)
        s.view.state = s.view.has_position ? GNSS_LOST : GNSS_SEARCHING;
    if (now - s.last_gsv >= GSV_MS) s.view.bars = 0;
    if (now - s.last_gga >= FIX_MS) {
        s.diag.quality = '-';
        s.diag.used = 0;
    }
    if (now - s.last_rmc >= FIX_MS) s.diag.rmc = '-';
    if (now - s.gsa_start >= FIX_MS) s.diag.gsa = '-';
    if (now - s.last_gsv < FIX_MS) memcpy(s.diag.cn0, s.burst, sizeof(s.burst));
    else memset(s.diag.cn0, 0, sizeof(s.diag.cn0));
    s.diag.overruns = liot_gnss_overruns();
    if (!debug.paused && memcmp(&debug.diagnostics, &s.diag, sizeof(s.diag))) {
        debug.diagnostics = s.diag;
        ++debug.revision;
    }
    if (now - s.last_log >= 10000) {
#ifdef CONFIG_E_BADGE_GNSS_RAW_LOG
        LOG_INF("UART23 RX=%u B TX=%u B", liot_gnss_rx_bytes(), tx_bytes);
#endif
        LOG_INF("baud=%u bytes=%u lines=%u state=%d used=%u bars=%u overruns=%u",
                rates[s.rate], liot_gnss_rx_bytes(), s.lines, s.view.state, s.diag.used,
                s.view.bars, s.diag.overruns);
        LOG_INF("GGA=%c used=%u RMC=%c GSA=%c CN0=%u/%u/%u/%u",
                s.diag.quality, s.diag.used, s.diag.rmc, s.diag.gsa,
                s.diag.cn0[0], s.diag.cn0[1], s.diag.cn0[2], s.diag.cn0[3]);
        s.last_log = now;
    }
    return &s.view;
}
