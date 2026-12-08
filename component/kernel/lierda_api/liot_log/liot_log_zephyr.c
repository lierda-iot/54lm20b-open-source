/* SPDX-License-Identifier: Apache-2.0 */
#include "liot_log.h"
#include <errno.h>
#include <string.h>
#include <zephyr/logging/log_backend.h>
#include <zephyr/logging/log_backend_std.h>
#include <zephyr/logging/log_output.h>
#include <zephyr/sys/atomic.h>

BUILD_ASSERT(IS_ENABLED(CONFIG_LOG_MODE_DEFERRED), "USB logging must be deferred");
/* Zephyr's log processing serializes this formatter. Collect one complete
 * message so API logs cannot interleave its formatter output chunks. */
static char liot_log_zephyr_message[CONFIG_OPENSDK_LOG_RECORD_SIZE + 1];
static size_t liot_log_zephyr_used;
static atomic_t liot_log_zephyr_panicking;
static int liot_log_zephyr_output(uint8_t *data, size_t size, void *context)
{
    ARG_UNUSED(context);
    size_t take = MIN(size, sizeof(liot_log_zephyr_message) - liot_log_zephyr_used);
    memcpy(liot_log_zephyr_message + liot_log_zephyr_used, data, take);
    liot_log_zephyr_used += take;
    return (int)size;
}
static uint8_t liot_log_zephyr_output_buffer[128];
LOG_OUTPUT_DEFINE(liot_log_zephyr_usb_log_output, liot_log_zephyr_output,
                  liot_log_zephyr_output_buffer, sizeof(liot_log_zephyr_output_buffer));
static void liot_log_zephyr_process(const struct log_backend *backend, union log_msg_generic *msg)
{
    ARG_UNUSED(backend);
    if (atomic_get(&liot_log_zephyr_panicking))
    {
        return;
    }
    liot_log_zephyr_used = 0;
    log_output_msg_process(&liot_log_zephyr_usb_log_output, &msg->log, log_backend_std_get_flags());
    unsigned level = log_msg_get_level(&msg->log);
    (void)liot_log_write(level ? (liot_log_level_t)level : LIOT_LOG_INFO, liot_log_zephyr_message,
                         liot_log_zephyr_used);
}
static void liot_log_zephyr_dropped(const struct log_backend *backend, uint32_t count)
{
    ARG_UNUSED(backend);
    if (atomic_get(&liot_log_zephyr_panicking))
    {
        return;
    }
    liot_log_zephyr_used = 0;
    log_output_dropped_process(&liot_log_zephyr_usb_log_output, count);
    (void)liot_log_write(LIOT_LOG_WARNING, liot_log_zephyr_message, liot_log_zephyr_used);
}
static void liot_log_zephyr_panic(const struct log_backend *backend)
{
    ARG_UNUSED(backend);
    /* USB and its workqueues cannot be relied on in panic/ISR context. Never
     * block the panic handler waiting for a disconnected terminal or worker. */
    atomic_set(&liot_log_zephyr_panicking, 1);
}
static const struct log_backend_api liot_log_zephyr_backend_api = {
    .process = liot_log_zephyr_process,
    .dropped = liot_log_zephyr_dropped,
    .panic = liot_log_zephyr_panic,
};
LOG_BACKEND_DEFINE(liot_log_zephyr_backend, liot_log_zephyr_backend_api, true);
