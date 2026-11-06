/* SPDX-License-Identifier: Apache-2.0 */
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/util.h>
#include "codec_board.h"
#include "user_main.h"
#ifdef CONFIG_CODEC_DEMO_FLASH_PLAYBACK
#include "pcm_playback.h"
#endif
#ifdef CONFIG_CODEC_DEMO_PCM_UPLOAD
#include "pcm_upload.h"
#endif
#ifdef CONFIG_CODEC_DEMO_FLASH_TEST_ONLY
#include "codec_flash_test.h"
#endif

LOG_MODULE_REGISTER(demo_codec, LOG_LEVEL_INF);

#define SAMPLE_RATE 16000U
#define FRAME_BYTES 4U
#define BLOCK_BYTES (256U * FRAME_BYTES)
#define RECORD_BYTES (SAMPLE_RATE * CONFIG_CODEC_DEMO_RECORD_SECONDS * FRAME_BYTES)
#define WARMUP_BYTES (SAMPLE_RATE / 5U * FRAME_BYTES)
BUILD_ASSERT(CONFIG_CODEC_DEMO_MIC_GAIN_DB % 6 == 0, "Mic gain needs 6 dB steps");

/* Keep both RX slots for diagnosis; ES8311 has one analog ADC. */
static uint8_t recording[RECORD_BYTES];
static uint8_t block[BLOCK_BYTES];

struct slot_stats {
    int16_t min, max;
    int64_t sum;
    uint64_t squares;
    uint32_t zeros, clipped, peak;
};

static uint32_t integer_sqrt(uint64_t value)
{
    uint64_t root = 0, bit = UINT64_C(1) << 62;

    while (bit > value) bit >>= 2;
    while (bit) {
        if (value >= root + bit) {
            value -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return (uint32_t)root;
}

static unsigned int inspect_recording(void)
{
    struct slot_stats stats[2] = {
        { .min = INT16_MAX, .max = INT16_MIN },
        { .min = INT16_MAX, .max = INT16_MIN },
    };
    const uint32_t frames = RECORD_BYTES / FRAME_BYTES;
    uint64_t ac_power[2];

    for (size_t offset = 0; offset < RECORD_BYTES; offset += FRAME_BYTES) {
        for (unsigned int slot = 0; slot < 2; ++slot) {
            int32_t sample = (int16_t)sys_get_le16(&recording[offset + slot * 2]);
            uint32_t magnitude = sample < 0 ? -sample : sample;
            struct slot_stats *s = &stats[slot];

            s->min = MIN(s->min, sample);
            s->max = MAX(s->max, sample);
            s->peak = MAX(s->peak, magnitude);
            s->sum += sample;
            s->squares += (int64_t)sample * sample;
            s->zeros += sample == 0;
            s->clipped += magnitude >= 32760U;
        }
    }
    for (unsigned int slot = 0; slot < 2; ++slot) {
        struct slot_stats *s = &stats[slot];
        /* Remove DC before selecting the more active slot. */
        ac_power[slot] = s->squares - (uint64_t)(s->sum * s->sum) / frames;
        LOG_INF("RX slot %u: min=%d max=%d peak=%u mean=%d RMS=%u AC_RMS=%u zero=%u/%u clipped=%u",
                slot, s->min, s->max, s->peak, (int)(s->sum / frames),
                integer_sqrt(s->squares / frames), integer_sqrt(ac_power[slot] / frames),
                s->zeros, frames, s->clipped);
    }
    unsigned int selected = CONFIG_CODEC_DEMO_PLAYBACK_SLOT < 0 ?
                            (ac_power[1] > ac_power[0] ? 1U : 0U) :
                            (unsigned int)CONFIG_CODEC_DEMO_PLAYBACK_SLOT;
    LOG_INF("Playback uses RX slot %u, copied to both TX slots", selected);
    if (stats[selected].min == stats[selected].max) {
        LOG_WRN("Selected slot is constant; check microphone input, bias and DOUT -> P1.05");
    }
    if (stats[selected].clipped) LOG_WRN("Clipping detected; reduce microphone gain");
    return selected;
}

static int read_exact(liot_codec_handle_t handle, uint8_t *data, size_t bytes)
{
    size_t received = 0;
    int ret = liot_codec_read(handle, data, bytes, &received, 1000);

    if (ret || received != bytes) {
        LOG_ERR("Recording read failed: %d, received %u/%u bytes", ret,
                (unsigned int)received, (unsigned int)bytes);
        return ret ? ret : -EIO;
    }
    return 0;
}

static int write_exact(liot_codec_handle_t handle, size_t bytes)
{
    size_t accepted = 0;
    int ret = liot_codec_write(handle, block, bytes, &accepted, 1000);

    if (ret || accepted != bytes) {
        LOG_ERR("Playback write failed: %d, accepted %u/%u bytes", ret,
                (unsigned int)accepted, (unsigned int)bytes);
        return ret ? ret : -EIO;
    }
    return 0;
}

static int release_codec(liot_codec_handle_t *handle)
{
    int ret = liot_codec_stop(*handle);

    if (ret) {
        LOG_ERR("Codec stop failed: %d; leaving resources intact", ret);
        return ret;
    }
    ret = liot_codec_close(*handle);
    if (ret) LOG_ERR("Codec close failed: %d", ret);
    else *handle = NULL;
    return ret;
}

int user_main(void)
{
#ifdef CONFIG_CODEC_DEMO_FLASH_PLAYBACK
    return pcm_playback_run();
#endif
#ifdef CONFIG_CODEC_DEMO_PCM_UPLOAD
    return pcm_upload_run();
#endif
#ifdef CONFIG_CODEC_DEMO_FLASH_TEST_ONLY
    return codec_flash_test_run();
#endif
    liot_codec_config_t config;
    liot_codec_handle_t handle = NULL;
    int ret = codec_board_config(&config);

    if (ret) return ret;
    LOG_INF("Codec recording test: %s, 16000 Hz, signed LE16, two slots",
            config.codecDev->info.name);
    LOG_INF("One test per reset: record %u s -> pause -> playback; mic gain %u dB",
            CONFIG_CODEC_DEMO_RECORD_SECONDS, CONFIG_CODEC_DEMO_MIC_GAIN_DB);
    config.mode = LIOT_CODEC_RECORD;
    ret = liot_codec_init(&config, &handle);
    if (ret) goto done;
    ret = liot_codec_set_mic_gain(handle, CONFIG_CODEC_DEMO_MIC_GAIN_DB);
    if (ret) goto cleanup;
    LOG_INF("[REC] Get ready: recording starts in 3 seconds");
    k_msleep(3000);
    LOG_INF("[REC] Recording starts; speak now! First 200 ms are discarded");
    ret = liot_codec_start(handle);
    if (ret) goto cleanup;
    /* Read continuously during settling; sleeping here would overflow RX. */
    for (size_t offset = 0; offset < WARMUP_BYTES;) {
        size_t bytes = MIN(sizeof(block), WARMUP_BYTES - offset);
        ret = read_exact(handle, block, bytes);
        if (ret) goto cleanup;
        offset += bytes;
    }
    for (size_t offset = 0; offset < sizeof(recording);) {
        size_t bytes = MIN(sizeof(block), sizeof(recording) - offset);
        ret = read_exact(handle, &recording[offset], bytes);
        if (ret) goto cleanup;
        offset += bytes;
    }
    ret = release_codec(&handle);
    if (ret) goto done;
    LOG_INF("[REC] Recording finished: %u s, %u frames, %u bytes",
            CONFIG_CODEC_DEMO_RECORD_SECONDS, (unsigned int)(RECORD_BYTES / FRAME_BYTES),
            (unsigned int)RECORD_BYTES);
    unsigned int slot = inspect_recording();
    k_msleep(1000);

    config.mode = LIOT_CODEC_PLAYBACK;
    ret = liot_codec_init(&config, &handle);
    if (ret) goto done;
    ret = liot_codec_set_volume(handle, CONFIG_CODEC_DEMO_VOLUME);
    if (!ret) ret = liot_codec_set_mute(handle, false);
    if (ret) goto cleanup;
    LOG_INF("[PLAY] Playback starts: %u s, volume %u%%",
            CONFIG_CODEC_DEMO_RECORD_SECONDS, CONFIG_CODEC_DEMO_VOLUME);
    ret = liot_codec_start(handle);
    if (ret) goto cleanup;
    for (size_t offset = 0; offset < sizeof(recording);) {
        size_t bytes = MIN(sizeof(block), sizeof(recording) - offset);
        for (size_t i = 0; i < bytes; i += FRAME_BYTES) {
            uint16_t sample = sys_get_le16(&recording[offset + i + slot * 2]);
            sys_put_le16(sample, &block[i]);
            sys_put_le16(sample, &block[i + 2]);
        }
        ret = write_exact(handle, bytes);
        if (ret) goto cleanup;
        offset += bytes;
    }
    /* stop() drops queued PCM. Push 512 ms of silence, then allow another
     * 512 ms for the current Zephyr backend's <= 12 queued 16 ms blocks.
     * This preserves the recording tail without adding a public drain API.
     */
    memset(block, 0, sizeof(block));
    for (unsigned int i = 0; i < 32; ++i) {
        ret = write_exact(handle, sizeof(block));
        if (ret) goto cleanup;
    }
    k_msleep(512);
    ret = release_codec(&handle);
    if (ret) goto done;
    LOG_INF("[PLAY] Playback finished");
    LOG_INF("Test finished; reset the board to record again");
    return 0;

cleanup:
    {
        int released = release_codec(&handle);
        if (!ret) ret = released;
    }
done:
    LOG_ERR("Recording test aborted: %d; reset after checking the first error", ret);
    return ret;
}
