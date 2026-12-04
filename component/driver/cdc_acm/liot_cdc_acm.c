/* SPDX-License-Identifier: Apache-2.0 */
#include "liot_cdc_acm.h"
#include "liot_cdc_acm_port.h"

#include <errno.h>
#include <stdatomic.h>
#include <string.h>

struct liot_cdc_acm_block
{
    size_t size;
    uint32_t sequence;
    uint8_t data[CONFIG_OPENSDK_CDC_ACM_TX_BLOCK_SIZE];
};

static struct liot_cdc_acm_block liot_cdc_acm_queue[CONFIG_OPENSDK_CDC_ACM_TX_QUEUE_DEPTH];
static unsigned liot_cdc_acm_head;
static unsigned liot_cdc_acm_count;
static bool liot_cdc_acm_initializing;
static uint32_t liot_cdc_acm_processed_sequence;
static liot_cdc_acm_stats_t liot_cdc_acm_counters;
static atomic_uint liot_cdc_acm_contention_drops;

static bool liot_cdc_acm_pump(void)
{
    struct liot_cdc_acm_block block;
    int rc = liot_cdc_acm_port_lock();
    if (rc)
    {
        return false;
    }
    if (!liot_cdc_acm_counters.initialized || !liot_cdc_acm_count || !liot_cdc_acm_port_ready())
    {
        liot_cdc_acm_port_unlock();
        return false;
    }
    block = liot_cdc_acm_queue[liot_cdc_acm_head];
    liot_cdc_acm_port_unlock();

    size_t accepted = 0;
    rc = liot_cdc_acm_port_write(block.data, block.size, &accepted,
                                 CONFIG_OPENSDK_CDC_ACM_TX_TIMEOUT_MS);
    while (liot_cdc_acm_port_lock())
    {
        liot_cdc_acm_port_sleep_ms(1);
    }
    if (accepted > block.size)
    {
        accepted = 0;
        rc = -EIO;
    }
    if (!rc && accepted != block.size)
    {
        rc = -EIO;
    }
    if (rc)
    {
        ++liot_cdc_acm_counters.transport_errors;
        ++liot_cdc_acm_counters.dropped_blocks;
        liot_cdc_acm_counters.last_error = rc;
    }
    else
    {
        ++liot_cdc_acm_counters.submitted_blocks;
    }
    liot_cdc_acm_counters.submitted_bytes += accepted;
    liot_cdc_acm_processed_sequence = block.sequence;
    liot_cdc_acm_head = (liot_cdc_acm_head + 1) % CONFIG_OPENSDK_CDC_ACM_TX_QUEUE_DEPTH;
    --liot_cdc_acm_count;
    liot_cdc_acm_port_unlock();
    return true;
}

int liot_cdc_acm_init(void)
{
    int rc = liot_cdc_acm_port_lock();
    if (rc)
    {
        return rc;
    }
    if (liot_cdc_acm_counters.initialized)
    {
        liot_cdc_acm_port_unlock();
        return 0;
    }
    if (liot_cdc_acm_initializing)
    {
        liot_cdc_acm_port_unlock();
        return -EBUSY;
    }
    liot_cdc_acm_initializing = true;
    liot_cdc_acm_port_unlock();

    rc = liot_cdc_acm_port_init();
    if (!rc)
    {
        rc = liot_cdc_acm_port_worker_start(liot_cdc_acm_pump);
    }
    while (liot_cdc_acm_port_lock())
    {
        liot_cdc_acm_port_sleep_ms(1);
    }
    if (!rc)
    {
        liot_cdc_acm_counters.initialized = true;
    }
    else
    {
        liot_cdc_acm_counters.last_error = rc;
    }
    liot_cdc_acm_initializing = false;
    liot_cdc_acm_port_unlock();
    liot_cdc_acm_port_wake();
    return rc;
}

bool liot_cdc_acm_ready(void)
{
    if (liot_cdc_acm_port_lock())
    {
        return false;
    }
    bool ready = liot_cdc_acm_counters.initialized && liot_cdc_acm_port_ready();
    liot_cdc_acm_port_unlock();
    return ready;
}

int liot_cdc_acm_write(const void *data, size_t size)
{
    if (liot_cdc_acm_port_in_isr())
    {
        return -EWOULDBLOCK;
    }
    if (!data || !size)
    {
        return -EINVAL;
    }
    if (size > CONFIG_OPENSDK_CDC_ACM_TX_BLOCK_SIZE)
    {
        return -EMSGSIZE;
    }
    int rc = liot_cdc_acm_port_lock();
    if (rc)
    {
        atomic_fetch_add(&liot_cdc_acm_contention_drops, 1);
        return rc;
    }
    if (liot_cdc_acm_count == CONFIG_OPENSDK_CDC_ACM_TX_QUEUE_DEPTH)
    {
        ++liot_cdc_acm_counters.dropped_blocks;
        liot_cdc_acm_port_unlock();
        return -ENOSPC;
    }
    unsigned tail =
        (liot_cdc_acm_head + liot_cdc_acm_count) % CONFIG_OPENSDK_CDC_ACM_TX_QUEUE_DEPTH;
    struct liot_cdc_acm_block *block = &liot_cdc_acm_queue[tail];
    memcpy(block->data, data, size);
    block->size = size;
    block->sequence = ++liot_cdc_acm_counters.accepted_blocks;
    ++liot_cdc_acm_count;
    liot_cdc_acm_port_unlock();
    liot_cdc_acm_port_wake();
    return 0;
}

int liot_cdc_acm_read(void *data, size_t capacity, size_t *received)
{
    if (!received)
    {
        return -EINVAL;
    }
    *received = 0;
    if (liot_cdc_acm_port_in_isr())
    {
        return -EWOULDBLOCK;
    }
    if (!data || !capacity)
    {
        return -EINVAL;
    }
    if (!liot_cdc_acm_ready())
    {
        return -ENOTCONN;
    }
    return liot_cdc_acm_port_read(data, capacity, received);
}

int liot_cdc_acm_get_stats(liot_cdc_acm_stats_t *stats)
{
    if (!stats)
    {
        return -EINVAL;
    }
    int rc = liot_cdc_acm_port_lock();
    if (rc)
    {
        return rc;
    }
    *stats = liot_cdc_acm_counters;
    stats->queued_blocks = liot_cdc_acm_count;
    stats->connected = stats->initialized && liot_cdc_acm_port_ready();
    stats->dropped_blocks += atomic_load(&liot_cdc_acm_contention_drops);
    liot_cdc_acm_port_get_rx_stats(&stats->rx_received_bytes, &stats->rx_dropped_bytes);
    liot_cdc_acm_port_unlock();
    return 0;
}

int liot_cdc_acm_flush(uint32_t timeout_ms)
{
    if (liot_cdc_acm_port_in_isr())
    {
        return -EWOULDBLOCK;
    }
    uint64_t start = liot_cdc_acm_port_uptime_ms();
    uint32_t target = 0;
    bool captured = false;
    for (;;)
    {
        int rc = liot_cdc_acm_port_lock();
        if (!rc)
        {
            if (!captured)
            {
                target = liot_cdc_acm_counters.accepted_blocks;
                captured = true;
            }
            bool done =
                !liot_cdc_acm_count || (int32_t)(liot_cdc_acm_processed_sequence - target) >= 0;
            liot_cdc_acm_port_unlock();
            if (done)
            {
                return 0;
            }
        }
        if (!timeout_ms)
        {
            return -EAGAIN;
        }
        if (liot_cdc_acm_port_uptime_ms() - start >= timeout_ms)
        {
            return -ETIMEDOUT;
        }
        liot_cdc_acm_port_wake();
        liot_cdc_acm_port_sleep_ms(1);
    }
}
