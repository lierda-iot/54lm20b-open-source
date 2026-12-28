/* Native regression test. Inject UART fragments, not pre-parsed coordinates. */
#include "gnss_service.h"
#include "liot_gnss_port.h"
#include "nmea_parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "Line %d: %s\n", __LINE__, #expr); exit(1); \
} } while (0)

static uint32_t baud, overflows;
static int fail;
static char stream[1024];
static size_t bytes;
static bool tx_connected;
static size_t sent;

bool liot_gnss_port_tx_enabled(void) { return baud && tx_connected; }

int liot_gnss_port_write(const uint8_t *data, size_t size)
{
    CHECK(data != NULL);
    if (!liot_gnss_port_tx_enabled()) return -ENOTSUP;
    sent += size;
    return 0;
}

int liot_gnss_port_open(uint32_t rate)
{
    baud = rate;
    bytes = overflows = 0;
    return fail ? -EIO : 0;
}

void liot_gnss_port_close(void) { baud = 0; }
uint32_t liot_gnss_port_overruns(void) { return overflows; }

size_t liot_gnss_port_read(uint8_t *out, size_t n)
{
    if (n > bytes) n = bytes;
    memcpy(out, stream, n);
    bytes -= n;
    memmove(stream, stream+n, bytes);
    return n;
}

static void send(const char *body)
{
    unsigned crc = 0;
    for (const char *p = body; *p; ++p) crc ^= *p;
    CHECK(bytes + strlen(body) + 7 < sizeof(stream));
    bytes += sprintf(stream+bytes, "$%s*%02X\r\n", body, crc);
}

static void coordinates(void)
{
    struct liot_gnss_event e;
    char out[24];
    CHECK(nmea_parse("$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47",&e));
    CHECK(e.latitude_e7 == 481173000 && e.longitude_e7 == 115166667);
    CHECK(e.fix && e.satellites == 8);
    CHECK(!nmea_parse("$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*46",&e));
    CHECK(!nmea_parse("$GPGGA*00",&e));
    CHECK(!nmea_parse("$GPGGA,,,,,,,,,,*ZZ",&e));
    gnss_format_coordinate(out, -899999999, true);
    CHECK(!strcmp(out, "S 90° 00′ 00″"));
    gnss_format_coordinate(out, 1800000000, false);
    CHECK(!strcmp(out, "E 180° 00′ 00″"));
    send("GNRMC,123456,A,3060.0000,N,12000.000,E,0,0,251226");
    send("GNRMC,123456,A,3016.0000,W,12000.000,E,0,0,251226");
    send("GNRMC,123456,A,3016.0000,S,18000.100,W,0,0,251226");
    send("GNRMC,123456,A,9000.0010,S,12000.100,W,0,0,251226");
    CHECK(gnss_service_poll(1)->state == GNSS_STARTING);
}

static void lifecycle(void)
{
    const struct gnss_view *v;
    CHECK(baud == 115200);
    CHECK(gnss_service_poll(3000)->state == GNSS_NO_DATA && baud == 9600);
    send("BDGGA,123456,,,,,0,00,99.0,,,,,,");
    CHECK(gnss_service_poll(3200)->state == GNSS_SEARCHING);
    CHECK(gnss_service_poll(6500)->state == GNSS_SEARCHING && baud == 9600);
    send("GNRMC,123457,A,3016.46667,S,12007.75000,W,0,0,251226,,,A");
    size_t tail = bytes-9;
    bytes = 9;
    CHECK(gnss_service_poll(6600)->state == GNSS_SEARCHING);
    memmove(stream, stream+9, tail);
    bytes = tail;
    v = gnss_service_poll(6700);
    CHECK(v->state == GNSS_FIXED && v->has_position);
    CHECK(v->lat == -302744445 && v->lon == -1201291667);
    send("GNRMC,123458,V,,,,,,,251226,,,N");
    v = gnss_service_poll(7000);
    CHECK(v->state == GNSS_LOST && v->has_position && v->lat == -302744445);
    memset(stream, 'x', 171);
    stream[0] = '$';
    bytes = 171;
    send("GBGGA,123459,3016.46667,N,12007.75000,E,1,08,0.9,22,M,,M,,");
    CHECK(gnss_service_poll(7300)->state == GNSS_FIXED);
    CHECK(gnss_service_poll(10800)->state == GNSS_LOST);
    CHECK(gnss_service_poll(15300)->state == GNSS_NO_DATA && baud == 115200);
    gnss_service_close();
    CHECK(!baud && gnss_service_poll(15400) == NULL);
}

static void signal_and_recovery(void)
{
    fail = 1;
    uint32_t now = UINT32_MAX-2000;
    gnss_service_open(now);
    CHECK(gnss_service_poll(now)->state == GNSS_ERROR);
    fail = 0;
    now += 3000;
    CHECK(gnss_service_poll(now)->state == GNSS_NO_DATA);
    send("GPGSV,2,1,05,01,11,100,15,02,22,140,40,03,31,211,36,04,20,005,34");
    CHECK(gnss_service_poll(now+1)->bars == 0);
    send("GPGSV,2,2,05,05,36,007,35,1");
    const struct gnss_view *v = gnss_service_poll(now+2);
    CHECK(v->bars == 3 && !v->has_position && v->state == GNSS_SEARCHING);
    send("GNGSV,1,1,02,21,50,091,25,37,36,120,");
    CHECK(gnss_service_poll(now+1000)->bars == 2);
    send("GNGSV,1,1,01,21,50,091,22");
    CHECK(gnss_service_poll(now+2000)->bars == 1);
    send("GNGGA,123456,,,,,0,00,99.0,,,,,,");
    CHECK(gnss_service_poll(now+8000)->bars == 1);
    CHECK(gnss_service_poll(now+12000)->bars == 0);
    send("GNRMC,123457,A,3016.46667,N,12007.75000,E,0,0,251226");
    CHECK(gnss_service_poll(now+12001)->state == GNSS_FIXED);
    gnss_service_close();
}

static size_t traced_rx, traced_tx;
static void capture(enum liot_gnss_direction direction, const uint8_t *data, size_t size)
{
    CHECK(size && data);
    if (direction == LIOT_GNSS_RX) traced_rx += size;
    else traced_tx += size;
}

static void trace_test(void)
{
    static const uint8_t request[] = "TEST\r\n";
    gnss_service_open(0);
    CHECK(sent == 0);
    liot_gnss_set_trace(capture);
    CHECK(!liot_gnss_tx_enabled());
    CHECK(liot_gnss_write(request, sizeof(request)-1) == -ENOTSUP);
    CHECK(!sent && !traced_tx);
    tx_connected = true;
    CHECK(liot_gnss_write(request, sizeof(request)-1) == 0);
    CHECK(sent == sizeof(request)-1 && traced_tx == sent);
    send("GNGSA,A,1,,,,,,,,,,,,,,,");
    bytes += sprintf(stream+bytes, "$GNRMC,broken*ZZ\r\n");
    size_t expected = bytes;
    CHECK(gnss_service_poll(10)->state == GNSS_STARTING);
    CHECK(traced_rx == expected);
    liot_gnss_set_trace(NULL);
    gnss_service_close();
}

static void debug_test(void)
{
    char buf[512];
    gnss_service_open(0);
    gnss_debug_attach(buf, sizeof(buf));
    const struct gnss_debug *d = gnss_debug_get();
    CHECK(d->idle && !d->size && d->visible[0] == -1);
    bytes = sprintf(stream, "$GPGSV,1,1,0,1*54\r\n$GBGSV,1,1,0,1*46\r\n"
                            "$GLGSV,1,1,0,1*48\r\n$GAGSV,1,1,0,7*43\r\n$GNGSA,");
    gnss_service_poll(1);
    CHECK(!d->idle && d->baud == 115200 && !strcmp(d->lines, "$GPGSV,1,1,0,1*54"));
    for (int i = 0; i < 4; ++i) CHECK(d->visible[i] == 0);
    bytes = sprintf(stream, "partial*ZZ\r\n");
    gnss_service_poll(2);
    CHECK(!strcmp(d->lines + 4 * 18, "$GNGSA,partial*ZZ"));
    gnss_debug_pause(true);
    uint32_t held = d->revision;
    send("GPGSV,1,1,01,01,11,100,37,1");
    CHECK(gnss_service_poll(3)->bars == 3);
    CHECK(d->paused && held == d->revision && d->visible[0] == 0);
    gnss_debug_pause(false);
    CHECK(!d->paused && !d->size);
    for (int i = 0; i < 100; ++i) {
        send("BDGSV,1,1,01,01,11,100,37,1");
        gnss_service_poll(10+i);
        CHECK(d->size <= sizeof(buf) && d->visible[1] == 1);
        CHECK(!strncmp(d->lines, "$BDGSV", 6) && !d->lines[d->size - 1]);
    }
    gnss_service_poll(3000);
    CHECK(d->idle);
    send("GNGGA,123456,,,,,0,00,99.0,,,,,,");
    gnss_service_poll(6000);
    gnss_service_poll(10200);
    CHECK(d->visible[1] == -1);
    gnss_service_close();
    CHECK(!d->lines && !d->size);
}

int main(void)
{
    gnss_service_open(0);
    coordinates();
    lifecycle();
    signal_and_recovery();
    trace_test();
    debug_test();
    puts("GNSS parser, UART stream, coordinates, signal, timers and recovery OK");
    return 0;
}
