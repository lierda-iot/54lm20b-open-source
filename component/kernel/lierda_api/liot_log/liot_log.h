/* SPDX-License-Identifier: Apache-2.0 */
#ifndef LIOT_LOG_H
#define LIOT_LOG_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

typedef enum
{
    LIOT_LOG_OFF,
    LIOT_LOG_ERROR,
    LIOT_LOG_WARNING,
    LIOT_LOG_INFO,
    LIOT_LOG_DEBUG
} liot_log_level_t;

typedef struct
{
    liot_log_level_t level;
} liot_log_config_t;

typedef struct
{
    bool initialized;
    bool connected;
    uint32_t queued;
    uint32_t accepted_records;
    uint32_t dropped_records;
    uint32_t truncated_records;
    uint32_t submitted_records;
    uint32_t submitted_bytes;
    uint32_t transport_errors;
    int last_error;
} liot_log_stats_t;

/* LOG is a formatting service over the single shared CDC ACM driver.
 * Thread context only; no USB types, log device object or separate log port.
 * Init starts CDC without waiting for a terminal. Repeated log init returns
 * -EALREADY; CDC itself may already be initialized by another application user.
 * Startup writes may precede init and use the bounded shared CDC queue.
 */
int liot_log_init(const liot_log_config_t *config);
int liot_log_set_level(liot_log_level_t level);
/* Transport counters include all users of the shared CDC queue, not just LOG.
 * truncated_records is LOG-specific. Submission is not host acknowledgement. */
int liot_log_get_stats(liot_log_stats_t *stats);
/* Already formatted text (Zephyr backend, for example). Level filtering and
 * visible truncation still apply. Copies data before return; no implicit prefix.
 */
int liot_log_write(liot_log_level_t level, const void *data, size_t size);
int liot_log_vprintf(liot_log_level_t level, const char *tag, const char *format, va_list args);
int liot_log_printf(liot_log_level_t level, const char *tag, const char *format, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 3, 4)))
#endif
    ;
/* Drains the shared CDC queue, including non-log users, within the finite
 * timeout. Does not guarantee host receipt. Check transport/drop counters. */
int liot_log_flush(uint32_t timeout_ms);

#define LIOT_LOG_ERR(tag, ...) liot_log_printf(LIOT_LOG_ERROR, tag, __VA_ARGS__)
#define LIOT_LOG_WRN(tag, ...) liot_log_printf(LIOT_LOG_WARNING, tag, __VA_ARGS__)
#define LIOT_LOG_INF(tag, ...) liot_log_printf(LIOT_LOG_INFO, tag, __VA_ARGS__)
#define LIOT_LOG_DBG(tag, ...) liot_log_printf(LIOT_LOG_DEBUG, tag, __VA_ARGS__)

#ifdef __cplusplus
}
#endif
#endif
