/* SPDX-License-Identifier: Apache-2.0 */
#include <errno.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/crc.h>
#include <zephyr/sys/ring_buffer.h>
#include "pcm_store.h"
#include "pcm_upload.h"

LOG_MODULE_REGISTER(pcm_upload, LOG_LEVEL_INF);

/* Wire: LPCM | version:u8 | command:u8 | length:u16 | seq:u32 |
 * payload | CRC32(version..payload). All multibyte values are little-endian.
 */
#define PAYLOAD_MAX 1024U
enum { HELLO = 1, BEGIN = 2, DATA = 3, END = 4, ABORT = 5, CAPS = 6, BEGIN_AUDIO = 7 };
static const struct device *const uart = DEVICE_DT_GET(DT_NODELABEL(uart20));
RING_BUF_DECLARE(rx_ring, 4096);
K_SEM_DEFINE(rx_ready, 0, 1);
static atomic_t overflow;
static uint8_t header[12], payload[PAYLOAD_MAX];
static struct {
    bool valid;
    uint8_t command;
    uint32_t seq, crc;
    int status;
    uint32_t arg, extra;
} last;

static void uart_isr(const struct device *dev, void *context)
{
    ARG_UNUSED(context);
    uint8_t bytes[64];
    uart_irq_update(dev);
    while (uart_irq_rx_ready(dev)) {
        int count = uart_fifo_read(dev, bytes, sizeof(bytes));
        if (count <= 0) break;
        if (ring_buf_put(&rx_ring, bytes, (uint32_t)count) != (uint32_t)count)
            atomic_set(&overflow, 1);
        k_sem_give(&rx_ready);
    }
    if (uart_err_check(dev)) atomic_set(&overflow, 1);
}

static int get_byte(uint8_t *byte)
{
    int64_t deadline = k_uptime_get() + 1000;
    while (true) {
        if (atomic_get(&overflow)) return -EOVERFLOW;
        if (ring_buf_get(&rx_ring, byte, 1)) return 0;
        if (k_uptime_get() >= deadline) return -ETIMEDOUT;
        k_sem_take(&rx_ready, K_MSEC(1));
    }
}

static int receive(uint8_t *command, uint32_t *seq, uint16_t *length, uint32_t *crc)
{
    static const uint8_t magic[] = { 'L', 'P', 'C', 'M' };
    unsigned int matched = 0;
    uint8_t byte;
    int ret;
    while (matched < sizeof(magic)) {
        ret = get_byte(&byte);
        if (ret) return ret;
        if (byte == magic[matched]) ++matched;
        else matched = byte == magic[0] ? 1 : 0;
    }
    memcpy(header, magic, sizeof(magic));
    for (size_t i = 4; i < sizeof(header); ++i) {
        ret = get_byte(&header[i]);
        if (ret) return ret;
    }
    *command = header[5];
    *length = sys_get_le16(header + 6);
    *seq = sys_get_le32(header + 8);
    if (header[4] != 1 || *length > PAYLOAD_MAX) return -EPROTO;
    for (size_t i = 0; i < *length; ++i) {
        ret = get_byte(&payload[i]);
        if (ret) return ret;
    }
    uint8_t tail[4];
    for (size_t i = 0; i < sizeof(tail); ++i) {
        ret = get_byte(&tail[i]);
        if (ret) return ret;
    }
    *crc = sys_get_le32(tail);
    uint32_t calculated = crc32_ieee(header + 4, 8);
    calculated = crc32_ieee_update(calculated, payload, *length);
    return calculated == *crc ? 0 : -EBADMSG;
}

static void reply(uint8_t command, uint32_t seq, int status, uint32_t arg, uint32_t extra)
{
    uint8_t frame[28] = { 'L', 'P', 'C', 'M', 1, command | 0x80 };
    sys_put_le16(12, frame + 6);
    sys_put_le32(seq, frame + 8);
    sys_put_le32((uint32_t)status, frame + 12);
    sys_put_le32(arg, frame + 16);
    sys_put_le32(extra, frame + 20);
    sys_put_le32(crc32_ieee(frame + 4, 20), frame + 24);
    for (size_t i = 0; i < sizeof(frame); ++i) uart_poll_out(uart, frame[i]);
}

static int process(uint8_t command, uint16_t length, uint32_t *arg, uint32_t *extra)
{
    int ret;
    *arg = pcm_store_offset();
    *extra = 0;
    switch (command) {
    case CAPS:
        if (length) return -EINVAL;
        *arg = BIT(AUDIO_PCM) | BIT(AUDIO_MP3);
        *extra = 2;
        return 0;
    case HELLO: {
        if (length) return -EINVAL;
        struct pcm_info saved;
        ret = pcm_store_info(&saved);
        if (ret && ret != -ENOENT) return ret;
        *arg = pcm_store_capacity();
        *extra = ret ? 0 : saved.length;
        return 0;
    }
    case BEGIN: {
        if (length != 16 || sys_get_le32(payload + 8) != 16000 ||
            sys_get_le16(payload + 12) != 1 || sys_get_le16(payload + 14) != 16) return -EINVAL;
        struct pcm_info info = {
            .length = sys_get_le32(payload), .crc32 = sys_get_le32(payload + 4),
        };
        ret = pcm_store_begin(&info);
        break;
    }
    case BEGIN_AUDIO: {
        if (length != 20 || sys_get_le32(payload + 8) != AUDIO_MP3 ||
            sys_get_le32(payload + 12) != 16000 ||
            sys_get_le16(payload + 16) != 1 || sys_get_le16(payload + 18) != 16)
            return -EINVAL;
        struct pcm_info info = {
            .length = sys_get_le32(payload), .crc32 = sys_get_le32(payload + 4),
            .format = AUDIO_MP3,
        };
        ret = pcm_store_begin(&info);
        break;
    }
    case DATA:
        if (length <= 4) return -EINVAL;
        ret = pcm_store_append(sys_get_le32(payload), payload + 4, length - 4);
        break;
    case END: {
        if (length) return -EINVAL;
        ret = pcm_store_finish();
        struct pcm_info saved;
        if (!ret) ret = pcm_store_info(&saved);
        if (!ret) *extra = saved.crc32;
        break;
    }
    case ABORT:
        if (length) return -EINVAL;
        pcm_store_abort();
        ret = 0;
        break;
    default:
        return -ENOTSUP;
    }
    *arg = pcm_store_offset();
    return ret;
}

int pcm_upload_run(void)
{
    int ret = pcm_store_init();
    if (ret) { LOG_ERR("PCM Flash init failed: %d", ret); return ret; }
    if (!device_is_ready(uart)) return -ENODEV;
    LOG_INF("PCM/MP3 upload: UART20 TX=P1.16 RX=P1.17, %u 8N1, no flow control",
            (unsigned int)DT_PROP(DT_NODELABEL(uart20), current_speed));
    LOG_INF("Format: 16000 Hz mono PCM LE16 or MP3; capacity %u bytes", pcm_store_capacity());
    LOG_INF("Close the serial monitor and run tools/upload_pcm.py; BEGIN replaces the old song");
    LOG_INF("UART logs are disabled below; uploader receives binary acknowledgements");
    log_flush();
    const struct log_backend *backend = log_backend_get_by_name("log_backend_uart");
    if (backend) log_backend_disable(backend);
    ret = uart_irq_callback_user_data_set(uart, uart_isr, NULL);
    if (ret) return ret;
    uart_irq_tx_disable(uart);
    uart_irq_rx_enable(uart);
    int64_t last_activity = k_uptime_get();
    while (true) {
        uint8_t command = 0;
        uint32_t seq = 0, crc = 0, arg, extra;
        uint16_t length = 0;
        ret = receive(&command, &seq, &length, &crc);
        if (ret == -EOVERFLOW) {
            pcm_store_abort();
            last.valid = false;
            unsigned int key = irq_lock();
            ring_buf_reset(&rx_ring);
            atomic_clear(&overflow);
            irq_unlock(key);
            continue;
        }
        if (ret == -EBADMSG) { reply(command, seq, ret, pcm_store_offset(), 0); continue; }
        if (ret) {
            if (k_uptime_get() - last_activity > 60000) {
                pcm_store_abort();
                last.valid = false;
            }
            continue;
        }
        last_activity = k_uptime_get();
        /* Lost acknowledgements must not repeat erase/write/commit operations. */
        if (command != HELLO && last.valid && last.command == command &&
            last.seq == seq && last.crc == crc) {
            reply(command, seq, last.status, last.arg, last.extra);
            continue;
        }
        ret = process(command, length, &arg, &extra);
        if (command != HELLO) {
            last.valid = true;
            last.command = command;
            last.seq = seq;
            last.crc = crc;
            last.status = ret;
            last.arg = arg;
            last.extra = extra;
        }
        reply(command, seq, ret, arg, extra);
    }
}
