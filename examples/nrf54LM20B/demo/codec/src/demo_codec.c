/* SPDX-License-Identifier: Apache-2.0 */
#include <errno.h>
#include <inttypes.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>
#include "codec_board.h"
#include "user_main.h"

LOG_MODULE_REGISTER(demo_codec, LOG_LEVEL_INF);

#define FRAMES_PER_BLOCK 256U
#define SAMPLE_RATE 16000U
/* 500 Hz sine at 16 kHz, peak 8192 (-12 dBFS); both I2S slots identical.
 * One second tone, one second silence. No files, decoder or libm required. */
static const int16_t sine[] = {
    0, 1598, 3135, 4551, 5793, 6811, 7568, 8035,
    8192, 8035, 7568, 6811, 5793, 4551, 3135, 1598,
    0, -1598, -3135, -4551, -5793, -6811, -7568, -8035,
    -8192, -8035, -7568, -6811, -5793, -4551, -3135, -1598
};
BUILD_ASSERT(SAMPLE_RATE % ARRAY_SIZE(sine) == 0, "Test tone needs an integer period");
static uint8_t pcm[FRAMES_PER_BLOCK * 4U];

static void fill_pcm(uint32_t *frame)
{
    for (size_t i = 0; i < FRAMES_PER_BLOCK; ++i) {
        int16_t sample = *frame < SAMPLE_RATE ? sine[*frame % ARRAY_SIZE(sine)] : 0;
        uint16_t bits = (uint16_t)sample;
        /* Public PCM contract is signed little endian, interleaved L/R. */
        pcm[i * 4] = pcm[i * 4 + 2] = (uint8_t)bits;
        pcm[i * 4 + 1] = pcm[i * 4 + 3] = (uint8_t)(bits >> 8);
        *frame = (*frame + 1U) % (SAMPLE_RATE * 2U);
    }
}

int user_main(void)
{
    liot_codec_config_t config;
    liot_codec_handle_t handle = NULL;
    int ret = codec_board_config(&config);
    if (ret) return ret;
    LOG_INF("Codec playback: %s, 16000 Hz, signed LE16, two slots",
            config.codecDev->info.name);
    LOG_INF("Test sound: %u Hz, peak 8192 (-12 dBFS), 1 s tone / 1 s silence, volume %u%%",
            (unsigned)(SAMPLE_RATE / ARRAY_SIZE(sine)), CONFIG_CODEC_DEMO_VOLUME);
    ret = liot_codec_init(&config, &handle);
    if (ret) {
        LOG_ERR("Codec init failed: %d; check chip, address, supply and clocks", ret);
        return ret;
    }
    ret = liot_codec_set_volume(handle, CONFIG_CODEC_DEMO_VOLUME);
    if (!ret) ret = liot_codec_set_mute(handle, false);
    if (!ret) ret = liot_codec_start(handle);
    uint32_t frame = 0;
    uint64_t accepted = 0;
    int64_t next_log = k_uptime_get() + 5000;
    while (!ret) {
        fill_pcm(&frame);
        size_t written = 0;
        ret = liot_codec_write(handle, pcm, sizeof(pcm), &written, 1000);
        accepted += written / 4U;
        if (ret || written != sizeof(pcm)) {
            if (!ret) ret = -EIO;
            LOG_ERR("Playback write failed: %d, accepted %u/%u bytes", ret,
                    (unsigned)written, (unsigned)sizeof(pcm));
            break;
        }
        /* Queue backpressure paces playback; do not sleep between blocks. */
        if (k_uptime_get() >= next_log) {
            LOG_INF("Queued %" PRIu64 " PCM frames; verify sound at the speaker", accepted);
            next_log = k_uptime_get() + 5000;
        }
    }
    if (ret) LOG_ERR("Playback stopped with error: %d", ret);
    int stopped = liot_codec_stop(handle);
    if (stopped) LOG_ERR("Codec stop failed: %d", stopped);
    int closed = liot_codec_close(handle);
    if (closed) LOG_ERR("Codec close failed: %d", closed);
    return ret ? ret : stopped ? stopped : closed;
}
