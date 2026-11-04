/* SPDX-License-Identifier: Apache-2.0 */
#include <errno.h>
#include <zephyr/devicetree.h>
#include <zephyr/sys/util.h>
#include "codec_board.h"

#if defined(CONFIG_CODEC_DEMO_ES8311)
LIOT_ADD_CODEC(liot_codecDev_ES8311);
#define CODEC_DEVICE liot_codecDev_ES8311
BUILD_ASSERT(DT_NODE_HAS_COMPAT(DT_ALIAS(audio_codec), everest_es8311),
             "Selected ES8311 driver does not match the board codec node");
#elif defined(CONFIG_CODEC_DEMO_ES8374)
LIOT_ADD_CODEC(liot_codecDev_ES8374);
#define CODEC_DEVICE liot_codecDev_ES8374
BUILD_ASSERT(DT_NODE_HAS_COMPAT(DT_ALIAS(audio_codec), everest_es8374),
             "Selected ES8374 driver does not match the board codec node");
#endif

int codec_board_config(liot_codec_config_t *c)
{
    if (!c) return -EINVAL;
    *c = (liot_codec_config_t) {
        .codecDev = &CODEC_DEVICE,
        .mode = LIOT_CODEC_PLAYBACK,
        .sample_rate_hz = LIOT_CODEC_DEFAULT_SAMPLE_RATE_HZ,
        .sample_bits = LIOT_CODEC_DEFAULT_SAMPLE_BITS,
        .slot_bits = LIOT_CODEC_DEFAULT_SLOT_BITS,
        .channels = LIOT_CODEC_DEFAULT_CHANNELS,
    };
    return 0;
}
