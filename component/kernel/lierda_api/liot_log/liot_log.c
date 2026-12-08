/* SPDX-License-Identifier: Apache-2.0 */
#include "liot_log.h"
#include "liot_cdc_acm.h"
#include "liot_cdc_acm_port.h"

#include <errno.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

_Static_assert(CONFIG_OPENSDK_LOG_RECORD_SIZE <= CONFIG_OPENSDK_CDC_ACM_TX_BLOCK_SIZE,
               "Log records must fit one CDC ACM transport block");
static atomic_int liot_log_init_state;
static atomic_int liot_log_threshold = LIOT_LOG_INFO;
static atomic_uint liot_log_truncated_records;

static int liot_log_submit(liot_log_level_t level, const void *data, size_t size, bool truncated)
{
    if (liot_cdc_acm_port_in_isr())
    {
        return -EWOULDBLOCK;
    }
    if (!data || !size || level <= LIOT_LOG_OFF || level > LIOT_LOG_DEBUG)
    {
        return -EINVAL;
    }
    if ((int)level > atomic_load(&liot_log_threshold))
    {
        return 0;
    }
    if (size > CONFIG_OPENSDK_LOG_RECORD_SIZE)
    {
        size = CONFIG_OPENSDK_LOG_RECORD_SIZE;
        truncated = true;
    }
    if (!truncated)
    {
        return liot_cdc_acm_write(data, size);
    }
    static const char marker[] = "...[truncated]\r\n";
    char record[CONFIG_OPENSDK_LOG_RECORD_SIZE];
    memcpy(record, data, size);
    memcpy(record + size - (sizeof(marker) - 1), marker, sizeof(marker) - 1);
    int rc = liot_cdc_acm_write(record, size);
    if (!rc)
    {
        atomic_fetch_add(&liot_log_truncated_records, 1);
    }
    return rc;
}

int liot_log_write(liot_log_level_t level, const void *data, size_t size)
{
    return liot_log_submit(level, data, size, false);
}

int liot_log_init(const liot_log_config_t *config)
{
    if (liot_cdc_acm_port_in_isr())
    {
        return -EWOULDBLOCK;
    }
    if (!config || config->level < LIOT_LOG_OFF || config->level > LIOT_LOG_DEBUG)
    {
        return -EINVAL;
    }
    int expected = 0;
    if (!atomic_compare_exchange_strong(&liot_log_init_state, &expected, 1))
    {
        return -EALREADY;
    }
    int rc = liot_cdc_acm_init();
    if (!rc)
    {
        atomic_store(&liot_log_threshold, config->level);
        atomic_store(&liot_log_init_state, 2);
    }
    else
    {
        atomic_store(&liot_log_init_state, 0);
    }
    return rc;
}

int liot_log_set_level(liot_log_level_t level)
{
    if (liot_cdc_acm_port_in_isr())
    {
        return -EWOULDBLOCK;
    }
    if (level < LIOT_LOG_OFF || level > LIOT_LOG_DEBUG)
    {
        return -EINVAL;
    }
    atomic_store(&liot_log_threshold, level);
    return 0;
}

int liot_log_get_stats(liot_log_stats_t *stats)
{
    if (!stats)
    {
        return -EINVAL;
    }
    liot_cdc_acm_stats_t transport;
    int rc = liot_cdc_acm_get_stats(&transport);
    if (rc)
    {
        return rc;
    }
    *stats = (liot_log_stats_t){
        .initialized = atomic_load(&liot_log_init_state) == 2,
        .connected = transport.connected,
        .queued = transport.queued_blocks,
        .accepted_records = transport.accepted_blocks,
        .dropped_records = transport.dropped_blocks,
        .truncated_records = atomic_load(&liot_log_truncated_records),
        .submitted_records = transport.submitted_blocks,
        .submitted_bytes = transport.submitted_bytes,
        .transport_errors = transport.transport_errors,
        .last_error = transport.last_error,
    };
    return 0;
}

int liot_log_vprintf(liot_log_level_t level, const char *tag, const char *format, va_list args)
{
    if (liot_cdc_acm_port_in_isr())
    {
        return -EWOULDBLOCK;
    }
    if (!tag || !format || level <= LIOT_LOG_OFF || level > LIOT_LOG_DEBUG)
    {
        return -EINVAL;
    }
    if ((int)level > atomic_load(&liot_log_threshold))
    {
        return 0;
    }
    char record[CONFIG_OPENSDK_LOG_RECORD_SIZE];
    static const char *const names[] = {"OFF", "ERR", "WRN", "INF", "DBG"};
    int prefix = snprintf(record, sizeof(record), "[%llu] [%s] [%.24s] ",
                          (unsigned long long)liot_cdc_acm_port_uptime_ms(), names[level], tag);
    if (prefix < 0 || (size_t)prefix >= sizeof(record) - 3)
    {
        return -EIO;
    }
    size_t remaining = sizeof(record) - (size_t)prefix - 2;
    int formatted = vsnprintf(record + prefix, remaining, format, args);
    if (formatted < 0)
    {
        return -EINVAL;
    }
    bool truncated = (size_t)formatted >= remaining;
    size_t size = prefix + (truncated ? remaining - 1 : (size_t)formatted);
    while (size > (size_t)prefix && (record[size - 1] == '\n' || record[size - 1] == '\r'))
    {
        --size;
    }
    record[size++] = '\r';
    record[size++] = '\n';
    return liot_log_submit(level, record, size, truncated);
}

int liot_log_printf(liot_log_level_t level, const char *tag, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int rc = liot_log_vprintf(level, tag, format, args);
    va_end(args);
    return rc;
}

int liot_log_flush(uint32_t timeout_ms)
{
    return liot_cdc_acm_flush(timeout_ms);
}
