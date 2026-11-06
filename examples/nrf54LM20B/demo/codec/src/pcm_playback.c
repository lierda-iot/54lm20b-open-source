/* SPDX-License-Identifier: Apache-2.0 */
#include <errno.h>
#include <inttypes.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/util.h>
#include "codec_board.h"
#include "pcm_store.h"
#include "pcm_playback.h"
#include "mp3_playback.h"

LOG_MODULE_REGISTER(pcm_playback, LOG_LEVEL_INF);

#define MONO_BYTES_PER_SECOND 32000U
#define MONO_BYTES_PER_MS (MONO_BYTES_PER_SECOND / 1000U)
#define READ_BYTES 4096U
#define TX_BYTES 1024U

struct pcm_chunk {
    uint32_t offset;
    size_t length;
    uint8_t data[READ_BYTES];
};
/* 128 ms of mono PCM per chunk. Application reads/refills while the backend
 * queues and DMA continue sending previously accepted audio independently.
 */
static struct pcm_chunk chunks[2] __aligned(4);
static uint8_t tx[TX_BYTES] __aligned(4);

static int refill(struct pcm_chunk *chunk, uint32_t *offset, uint32_t total)
{
    chunk->offset = *offset;
    chunk->length = MIN(sizeof(chunk->data), total - *offset);
    if (!chunk->length) return 0;
    int64_t started = k_uptime_get();
    int ret = pcm_store_read(*offset, chunk->data, chunk->length);
    if (ret) {
        LOG_ERR("Flash read failed: PCM offset=%u bytes=%u err=%d", *offset,
                (unsigned int)chunk->length, ret);
        return ret;
    }
    int64_t elapsed = k_uptime_get() - started;
    if (elapsed >= 64) {
        LOG_WRN("Flash refill took %" PRId64 " ms; long reads may interrupt playback", elapsed);
    }
    *offset += chunk->length;
    return 0;
}

static int send_pcm(liot_codec_handle_t handle, size_t bytes)
{
    size_t accepted = 0;
    int ret = liot_codec_write(handle, tx, bytes, &accepted, 1000);
    if (ret || accepted != bytes) {
        LOG_ERR("I2S write failed: err=%d accepted=%u/%u bytes", ret,
                (unsigned int)accepted, (unsigned int)bytes);
        return ret ? ret : -EIO;
    }
    return 0;
}

int pcm_playback_run(void)
{
    struct pcm_info info;
    liot_codec_config_t config;
    liot_codec_handle_t handle = NULL;
    int ret = pcm_store_init();
    if (ret) { LOG_ERR("PCM Flash init failed: %d", ret); return ret; }
    ret = pcm_store_info(&info);
    if (ret) {
        LOG_ERR("No readable committed song: %d; upload PCM/MP3 in upload mode", ret);
        return ret;
    }
    LOG_INF("[FLASH] Song: %s, %u bytes, CRC32=0x%08x",
            info.format == AUDIO_MP3 ? "MP3" : "PCM", info.length, info.crc32);
    LOG_INF("[FLASH] Verifying complete song before playback");
    ret = pcm_store_verify(&info);
    if (ret) { LOG_ERR("Song CRC/read verification failed: %d; playback cancelled", ret); return ret; }
    LOG_INF("[FLASH] Song CRC verification: PASS");
    if (info.format == AUDIO_MP3) return mp3_playback_run(&info);
    uint32_t duration_ms = info.length / MONO_BYTES_PER_MS;

    uint32_t read_offset = 0;
    ret = refill(&chunks[0], &read_offset, info.length);
    if (!ret) ret = refill(&chunks[1], &read_offset, info.length);
    if (ret) return ret;
    ret = codec_board_config(&config);
    if (ret) return ret;
    config.mode = LIOT_CODEC_PLAYBACK;
    ret = liot_codec_init(&config, &handle);
    if (ret) { LOG_ERR("Codec init failed: %d", ret); return ret; }
    ret = liot_codec_set_volume(handle, CONFIG_CODEC_DEMO_VOLUME);
    if (!ret) ret = liot_codec_set_mute(handle, false);
    if (ret) goto cleanup;
    LOG_INF("[PLAY] Starting in 1 second: %s, 16000 Hz LE16 mono -> two I2S slots",
            config.codecDev->info.name);
    k_msleep(1000);
    LOG_INF("[PLAY] Playback starts, volume %u%%", CONFIG_CODEC_DEMO_VOLUME);
    ret = liot_codec_start(handle);
    if (ret) goto cleanup;

    unsigned int current = 0;
    uint32_t queued = 0;
    int64_t next_log = k_uptime_get() + 5000;
    while (chunks[current].length) {
        struct pcm_chunk *chunk = &chunks[current];
        for (size_t i = 0; i < chunk->length;) {
            /* Each signed 16-bit mono sample becomes one four-byte I2S frame.
             * Copy the bit pattern unchanged; do not rescale or normalize.
             */
            size_t mono_bytes = MIN(sizeof(tx) / 2U, chunk->length - i);
            for (size_t j = 0; j < mono_bytes; j += 2) {
                uint16_t sample = sys_get_le16(&chunk->data[i + j]);
                sys_put_le16(sample, &tx[j * 2]);
                sys_put_le16(sample, &tx[j * 2 + 2]);
            }
            ret = send_pcm(handle, mono_bytes * 2U);
            if (ret) goto cleanup;
            i += mono_bytes;
            queued += mono_bytes;
        }
        if (k_uptime_get() >= next_log) {
            LOG_INF("[PLAY] Queued PCM %u/%u bytes (%u/%u ms)", queued,
                    info.length, queued / MONO_BYTES_PER_MS, duration_ms);
            next_log = k_uptime_get() + 5000;
        }
        /* write() copied the samples, so this chunk can now be reused while
         * queued data is playing. The other chunk is already prefetched.
         */
        ret = refill(chunk, &read_offset, info.length);
        if (ret) goto cleanup;
        current ^= 1U;
    }
    if (queued != info.length) { ret = -EIO; goto cleanup; }
    LOG_INF("[PLAY] All %u PCM bytes queued; waiting for audio tail", queued);
    /* Current backend: <=12 pending 16 ms blocks. stop() discards pending
     * audio, so flush the song tail with 512 ms silence and wait 512 ms.
     */
    memset(tx, 0, sizeof(tx));
    for (unsigned int i = 0; i < 32; ++i) {
        ret = send_pcm(handle, sizeof(tx));
        if (ret) goto cleanup;
    }
    k_msleep(512);
cleanup:
    {
        int stopped = liot_codec_stop(handle);
        if (stopped) LOG_ERR("Codec stop failed: %d; resources retained", stopped);
        if (!ret) ret = stopped;
        if (!stopped) {
            int closed = liot_codec_close(handle);
            if (closed) LOG_ERR("Codec close failed: %d", closed);
            if (!ret) ret = closed;
        }
    }
    if (ret) LOG_ERR("[PLAY] Playback aborted: %d", ret);
    else LOG_INF("[PLAY] Playback finished; reset to play again");
    return ret;
}
