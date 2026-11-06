/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/byteorder.h>
#include "codec_board.h"
#include "mp3_decoder.h"
#include "mp3_playback.h"

LOG_MODULE_REGISTER(mp3_playback, LOG_LEVEL_INF);
static uint8_t tx[1024] __aligned(4);
/* Two decoded frames prefill 72 ms at 16 kHz before the first write starts DMA.
 * During subsequent decode, the existing codec queue supplies audio to DMA.
 */
static uint8_t prefill[2][1152 * 2];
static size_t prefill_samples[2];

static int read_flash(void *context, uint32_t offset, void *data, size_t bytes)
{
    const struct pcm_info *info = context;
    if (offset > info->length || bytes > info->length - offset) return -EINVAL;
    return pcm_store_read(offset, data, bytes);
}

static int write_block(liot_codec_handle_t handle, size_t n)
{
    size_t accepted = 0;
    int ret = liot_codec_write(handle, tx, n, &accepted, 1000);
    if (ret || accepted != n) {
        LOG_ERR("[PLAY] I2S write failed: %d, accepted=%u/%u", ret,
                (unsigned int)accepted, (unsigned int)n);
        return ret ? ret : -EIO;
    }
    return 0;
}

/* Keep partial blocks between MP3 frames: MPEG-2 frames have 576 samples,
 * whereas one backend DMA block has 256. Only pad once at the end of the song.
 */
static int queue_mono(liot_codec_handle_t handle, const uint8_t *pcm, size_t samples, size_t *used)
{
    for (size_t i = 0; i < samples; ++i) {
        uint16_t s = sys_get_le16(pcm + i * 2);
        sys_put_le16(s, tx + *used);
        sys_put_le16(s, tx + *used + 2);
        *used += 4;
        if (*used == sizeof(tx)) {
            int ret = write_block(handle, sizeof(tx));
            if (ret) return ret;
            *used = 0;
        }
    }
    return 0;
}

int mp3_playback_run(const struct pcm_info *info)
{
    struct mp3_decoder *decoder = NULL;
    liot_codec_handle_t handle = NULL;
    liot_codec_config_t config;
    /* The codec clock pump runs at priority 3. Keep decoding preemptible by
     * that thread even when CPU work takes longer than one DMA block. */
    int previous_priority = k_thread_priority_get(k_current_get());
    k_thread_priority_set(k_current_get(), 4);
    int ret = mp3_decoder_open(&decoder, read_flash, (void *)info, info->length);
    if (ret) { LOG_ERR("[MP3] Open failed: %d", ret); goto done; }
    unsigned int ready = 0;
    for (; ready < ARRAY_SIZE(prefill); ++ready) {
        const uint8_t *pcm;
        size_t samples;
        ret = mp3_decoder_next(decoder, &pcm, &samples);
        if (ret < 0) goto done;
        if (!ret) break;
        memcpy(prefill[ready], pcm, samples * 2);
        prefill_samples[ready] = samples;
    }
    if (!ready) { ret = -EBADMSG; goto done; }
    ret = codec_board_config(&config);
    if (ret) goto done;
    config.mode = LIOT_CODEC_PLAYBACK;
    ret = liot_codec_init(&config, &handle);
    if (ret) goto done;
    ret = liot_codec_set_volume(handle, CONFIG_CODEC_DEMO_VOLUME);
    if (!ret) ret = liot_codec_set_mute(handle, false);
    if (ret) goto done;
    LOG_INF("[PLAY] MP3 starting in 1 second: 16000 Hz mono -> two I2S slots");
    k_msleep(1000);
    ret = liot_codec_start(handle);
    if (ret) goto done;
    LOG_INF("[PLAY] MP3 playback starts, volume %u%%", CONFIG_CODEC_DEMO_VOLUME);
    size_t used = 0;
    uint32_t total_samples = 0;
    int64_t next_log = k_uptime_get() + 5000;
    for (unsigned int i = 0; i < ready; ++i) {
        ret = queue_mono(handle, prefill[i], prefill_samples[i], &used);
        if (ret) goto done;
        total_samples += prefill_samples[i];
    }
    for (;;) {
        const uint8_t *pcm;
        size_t samples;
        ret = mp3_decoder_next(decoder, &pcm, &samples);
        if (ret < 0) goto done;
        if (!ret) break;
        ret = queue_mono(handle, pcm, samples, &used);
        if (ret) goto done;
        total_samples += samples;
        if (k_uptime_get() >= next_log) {
            LOG_INF("[PLAY] MP3 decoded/queued %u samples (%u ms)", total_samples,
                    total_samples / 16U);
            next_log = k_uptime_get() + 5000;
        }
    }
    if (used) {
        memset(tx + used, 0, sizeof(tx) - used);
        ret = write_block(handle, sizeof(tx));
        if (ret) goto done;
    }
    LOG_INF("[PLAY] MP3 all %u samples queued (%u ms); waiting for audio tail",
            total_samples, total_samples / 16U);
    memset(tx, 0, sizeof(tx));
    for (unsigned int i = 0; i < 32; ++i) {
        ret = write_block(handle, sizeof(tx));
        if (ret) goto done;
    }
    k_msleep(512);
done:
    if (handle) {
        int stopped = liot_codec_stop(handle);
        if (stopped) LOG_ERR("Codec stop failed: %d; resources retained", stopped);
        if (!ret) ret = stopped;
        if (!stopped) {
            int closed = liot_codec_close(handle);
            if (!ret) ret = closed;
        }
    }
    mp3_decoder_report(decoder);
    mp3_decoder_close(decoder);
    k_thread_priority_set(k_current_get(), previous_priority);
    if (ret) LOG_ERR("[PLAY] MP3 playback aborted: %d", ret);
    else LOG_INF("[PLAY] MP3 playback finished; reset to play again");
    return ret;
}
