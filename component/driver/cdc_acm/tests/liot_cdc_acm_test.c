/* SPDX-License-Identifier: Apache-2.0 */
#include "liot_cdc_acm.h"
#include "liot_cdc_acm_port.h"
#ifdef TEST_LOG
#include "liot_log.h"
#endif
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

static bool locked, is_isr, connected, pump_on_sleep;
static bool (*pump_fn)(void);
static uint64_t now;
static int init_error, tx_error;
static size_t partial;
static unsigned output_count, worker_starts;
static unsigned char output[128][CONFIG_OPENSDK_CDC_ACM_TX_BLOCK_SIZE + 1];
static size_t output_sizes[128];
static const unsigned char rx_data[] = {0, 0xff, 'R', 'X'};
static bool rx_available;

bool liot_cdc_acm_port_in_isr(void)
{
    return is_isr;
}
int liot_cdc_acm_port_lock(void)
{
    if (is_isr)
    {
        return -EWOULDBLOCK;
    }
    if (locked)
    {
        return -EBUSY;
    }
    locked = true;
    return 0;
}
void liot_cdc_acm_port_unlock(void)
{
    assert(locked);
    locked = false;
}
uint64_t liot_cdc_acm_port_uptime_ms(void)
{
    return now;
}
void liot_cdc_acm_port_sleep_ms(uint32_t ms)
{
    now += ms;
    if (pump_on_sleep && pump_fn)
    {
        pump_fn();
    }
}
int liot_cdc_acm_port_worker_start(bool (*pump)(void))
{
    ++worker_starts;
    pump_fn = pump;
    return 0;
}
void liot_cdc_acm_port_wake(void)
{
}
int liot_cdc_acm_port_init(void)
{
    return init_error;
}
bool liot_cdc_acm_port_ready(void)
{
    return connected;
}
int liot_cdc_acm_port_write(const void *data, size_t size, size_t *accepted, uint32_t timeout)
{
    assert(timeout > 0 && size <= CONFIG_OPENSDK_CDC_ACM_TX_BLOCK_SIZE);
    assert(output_count < 128);
    *accepted = tx_error ? partial : size;
    memcpy(output[output_count], data, *accepted <= size ? *accepted : 0);
    output_sizes[output_count++] = *accepted;
    return tx_error;
}
int liot_cdc_acm_port_read(void *data, size_t capacity, size_t *received)
{
    *received = 0;
    if (!rx_available)
    {
        return -EAGAIN;
    }
    assert(capacity >= sizeof(rx_data));
    memcpy(data, rx_data, sizeof(rx_data));
    *received = sizeof(rx_data);
    rx_available = false;
    return 0;
}
void liot_cdc_acm_port_get_rx_stats(uint32_t *received, uint32_t *dropped)
{
    *received = 4;
    *dropped = 2;
}
static liot_cdc_acm_stats_t stats(void)
{
    liot_cdc_acm_stats_t s;
    assert(!liot_cdc_acm_get_stats(&s));
    return s;
}
int main(void)
{
    unsigned char bytes[CONFIG_OPENSDK_CDC_ACM_TX_BLOCK_SIZE + 1];
    for (unsigned i = 0; i < sizeof(bytes); ++i)
    {
        bytes[i] = (unsigned char)i;
    }
    size_t received = 99;
    assert(liot_cdc_acm_read(bytes, sizeof(bytes), &received) == -ENOTCONN && !received);
    assert(liot_cdc_acm_get_stats(NULL) == -EINVAL);
    assert(liot_cdc_acm_write(NULL, 1) == -EINVAL);
    assert(liot_cdc_acm_write(bytes, 0) == -EINVAL);
    assert(liot_cdc_acm_write(bytes, sizeof(bytes)) == -EMSGSIZE);
    assert(!liot_cdc_acm_write(bytes, sizeof(bytes) - 1));
    memset(bytes, 0, sizeof(bytes)); /* queue must own a copy */
    assert(stats().queued_blocks == 1 && !stats().initialized);
    assert(liot_cdc_acm_flush(0) == -EAGAIN);
    init_error = -EIO;
    assert(liot_cdc_acm_init() == -EIO && stats().last_error == -EIO);
    init_error = 0;
    assert(!liot_cdc_acm_init());
    assert(!liot_cdc_acm_init() && worker_starts == 1);
    assert(!pump_fn());
    while (stats().queued_blocks < CONFIG_OPENSDK_CDC_ACM_TX_QUEUE_DEPTH)
    {
        assert(!liot_cdc_acm_write("queued", 6));
    }
    assert(liot_cdc_acm_write("overflow", 8) == -ENOSPC);
    assert(stats().dropped_blocks == 1);
    assert(liot_cdc_acm_flush(3) == -ETIMEDOUT);
    connected = true;
    while (pump_fn())
    {
    }
    assert(output_sizes[0] == CONFIG_OPENSDK_CDC_ACM_TX_BLOCK_SIZE);
    for (unsigned i = 0; i < output_sizes[0]; ++i)
    {
        assert(output[0][i] == (unsigned char)i);
    }
    assert(!stats().queued_blocks && !liot_cdc_acm_flush(0));
    assert(stats().submitted_blocks == CONFIG_OPENSDK_CDC_ACM_TX_QUEUE_DEPTH);
    assert(liot_cdc_acm_read(bytes, sizeof(bytes), &received) == -EAGAIN && !received);
    rx_available = true;
    assert(!liot_cdc_acm_read(bytes, sizeof(bytes), &received));
    assert(received == sizeof(rx_data) && !memcmp(bytes, rx_data, received));
    assert(stats().rx_received_bytes == 4 && stats().rx_dropped_bytes == 2);
    locked = true;
    assert(liot_cdc_acm_write("busy", 4) == -EBUSY);
    assert(liot_cdc_acm_flush(2) == -ETIMEDOUT);
    locked = false;
    is_isr = true;
    assert(liot_cdc_acm_init() == -EWOULDBLOCK);
    assert(liot_cdc_acm_write("irq", 3) == -EWOULDBLOCK);
    received = 99;
    assert(liot_cdc_acm_read(bytes, sizeof(bytes), &received) == -EWOULDBLOCK && !received);
    assert(liot_cdc_acm_flush(2) == -EWOULDBLOCK);
    is_isr = false;
    assert(stats().dropped_blocks == 2);
    assert(!liot_cdc_acm_write("partial transmission", 20));
    tx_error = -ETIMEDOUT;
    partial = 5;
    assert(pump_fn());
    assert(stats().transport_errors == 1 && stats().last_error == -ETIMEDOUT);
    assert(!stats().queued_blocks && !pump_fn()); /* no replay */
    tx_error = 0;
    pump_on_sleep = true;
    connected = false;
    assert(!liot_cdc_acm_write("reconnect", 9));
    assert(!pump_fn() && stats().queued_blocks == 1);
    connected = true;
    assert(!liot_cdc_acm_flush(20));
    assert(!memcmp(output[output_count - 1], "reconnect", 9));
#ifdef TEST_LOG
    const liot_log_config_t cfg = {.level = LIOT_LOG_INFO};
    assert(liot_log_init(NULL) == -EINVAL);
    assert(!liot_log_init(&cfg) && worker_starts == 1);
    assert(liot_log_init(&cfg) == -EALREADY);
    assert(liot_log_printf(LIOT_LOG_INFO, NULL, "x") == -EINVAL);
    assert(liot_log_write(LIOT_LOG_OFF, "x", 1) == -EINVAL);
    assert(liot_log_set_level((liot_log_level_t)-1) == -EINVAL);
    uint32_t before = stats().accepted_blocks;
    assert(!LIOT_LOG_DBG("filter", "hidden"));
    assert(stats().accepted_blocks == before);
    assert(!liot_log_set_level(LIOT_LOG_OFF));
    assert(!LIOT_LOG_ERR("filter", "hidden too"));
    assert(!liot_log_write(LIOT_LOG_INFO, "filtered", 8));
    assert(stats().accepted_blocks == before);
    assert(!liot_cdc_acm_write("raw bypasses log filter", 23));
    assert(stats().accepted_blocks == before + 1);
    assert(!liot_log_flush(20));
    assert(!liot_log_set_level(LIOT_LOG_DEBUG));
    assert(!LIOT_LOG_DBG("debug", "visible\n"));
    assert(pump_fn());
    assert(strstr((char *)output[output_count - 1], "visible\r\n"));
    char huge[1000];
    memset(huge, 'A', sizeof(huge));
    huge[999] = 0;
    assert(!LIOT_LOG_INF("long", "%s", huge));
    assert(pump_fn());
    assert(strstr((char *)output[output_count - 1], "...[truncated]\r\n"));
    assert(!liot_log_write(LIOT_LOG_WARNING, huge, sizeof(huge)));
    assert(pump_fn());
    assert(output_sizes[output_count - 1] == CONFIG_OPENSDK_LOG_RECORD_SIZE);
    liot_log_stats_t log_stats;
    assert(!liot_log_get_stats(&log_stats) && log_stats.truncated_records == 2);
    is_isr = true;
    assert(LIOT_LOG_INF("irq", "reject") == -EWOULDBLOCK);
    is_isr = false;
#endif
    puts("PASS: binary copy, startup/offline queue, overflow, reconnect, RX, partial I/O, ISR, "
         "finite flush");
#ifdef TEST_LOG
    puts("PASS: shared CDC initialization, LOG formatting/filter/truncation, independent raw "
         "transmission");
#endif
}
