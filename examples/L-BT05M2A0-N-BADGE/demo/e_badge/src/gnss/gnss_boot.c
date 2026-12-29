#include "gnss_boot.h"
#include "liot_gnss_port.h"
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <string.h>

LOG_MODULE_REGISTER(gnss_boot, LOG_LEVEL_INF);

static uint8_t snapshot[4096];
static uint32_t start_ms, first_ms, stop_ms, dropped;
static size_t used, offset;
static int result;
static bool capturing;

/* Exclusive UART ISR sink until the port is closed. No parsing or logging here. */
static void save(const uint8_t *data, size_t len)
{
    if (!used) first_ms = k_uptime_get_32();
    size_t n = MIN(len, sizeof(snapshot) - used);
    memcpy(snapshot + used, data, n);
    used += n;
    dropped += len - n;
}

static int start(void)
{
    start_ms = k_uptime_get_32();
    result = liot_gnss_port_capture(115200, save);
    capturing = result == 0;
    return 0; /* Diagnostics must not block normal startup. */
}
BUILD_ASSERT(CONFIG_SERIAL_INIT_PRIORITY < 51);
SYS_INIT(start, POST_KERNEL, 51);

static void finish(void)
{
    if (!capturing) return;
    liot_gnss_port_close();
    stop_ms = k_uptime_get_32();
    capturing = false;
}

static void dump(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(replay, dump);

static void dump(struct k_work *work)
{
    ARG_UNUSED(work);
    finish();
    if (!offset) {
        LOG_INF("BOOT UART23 115200 rc=%d start=%u first=%u stop=%u ms saved=%u dropped=%u",
                result, start_ms, first_ms, stop_ms, (unsigned)used, dropped);
    }
    /* Escape every non-printable byte, including CR/LF. Pace RTT output. */
    if (offset < used) {
        static const char hex[] = "0123456789ABCDEF";
        char text[113];
        size_t begin = offset, n = 0;
        while (offset < used && n + 4 < sizeof(text)) {
            uint8_t c = snapshot[offset++];
            if (c >= 32 && c <= 126 && c != '\\') {
                text[n++] = c;
            } else {
                text[n++] = '\\';
                text[n++] = 'x';
                text[n++] = hex[c >> 4];
                text[n++] = hex[c & 15];
            }
            if (c == '\n') break;
        }
        text[n] = 0;
        LOG_INF("BOOT RX[%04u] %s", (unsigned)begin, text);
        k_work_reschedule(&replay, K_MSEC(35));
    } else {
        LOG_INF("BOOT END bytes=%u", (unsigned)used);
    }
}

static int arm(void)
{
    LOG_INF("UART23 capture rc=%d start=%u ms LDO1_ready=%d", result, start_ms,
            device_is_ready(DEVICE_DT_GET(DT_NODELABEL(badge_gnss_backup))));
    k_work_schedule(&replay, K_TIMEOUT_ABS_MS(start_ms + 6000));
    return 0;
}
SYS_INIT(arm, APPLICATION, 90);

void gnss_boot_replay(void)
{
    /* Hand off to the live parser immediately if the page opens early. */
    struct k_work_sync sync;
    k_work_cancel_delayable_sync(&replay, &sync);
    finish();
    offset = 0;
    k_work_reschedule(&replay, K_NO_WAIT);
}
