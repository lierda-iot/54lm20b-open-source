/*
 * SPDX-FileCopyrightText: 2023 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Apache-2.0
 * Adapted from esp_codec_dev; see ../README.md.
 */
#include <errno.h>
#include "liot_codecDev.h"

/* Callbacks execute under the service lock. No global mutable chip state. */
#define TRY(expr) do { int result_ = (expr); if (result_ < 0) return result_; } while (0)
static int wr(liot_codec_handle_t h, uint8_t reg, uint8_t value)
{
    return liot_hal_codec_write_reg(h, reg, value);
}
static int update(liot_codec_handle_t h, uint8_t reg, uint8_t mask, uint8_t bits)
{
    uint8_t value;
    TRY(liot_hal_codec_read_reg(h, reg, &value));
    return wr(h, reg, (value & (uint8_t)~mask) | (bits & mask));
}
struct reg_value { uint8_t reg, value; };
static int sequence(liot_codec_handle_t h, const struct reg_value *s, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        TRY(wr(h, s[i].reg, s[i].value));
    }
    return 0;
}
#define SEQUENCE(h, s) sequence(h, s, sizeof(s) / sizeof((s)[0]))
static int configuration(liot_codec_handle_t h, liot_codec_config_t *c, uint32_t *mclk)
{
    TRY(liot_hal_codec_get_config(h, c, mclk));
    if (c->mode != LIOT_CODEC_RECORD && c->mode != LIOT_CODEC_PLAYBACK &&
        c->mode != LIOT_CODEC_DUPLEX) return -EINVAL;
    if (c->sample_bits != 16 || c->slot_bits != 16 || c->channels != 2)
        return -ENOTSUP;
    return 0;
}

static int mute(liot_codec_handle_t h, bool enable)
{
    return update(h, 0x36, 0x20, enable ? 0x20 : 0);
}
static int stop(liot_codec_handle_t h)
{
    liot_codec_config_t c;
    uint32_t mclk;
    TRY(configuration(h, &c, &mclk));
    TRY(mute(h, true));
    if (c.mode & LIOT_CODEC_PLAYBACK) {
        TRY(update(h, 0x1a, 0x08, 0x08));
        TRY(update(h, 0x1a, 0x20, 0x00));
        TRY(wr(h, 0x1d, 0x12));
        TRY(wr(h, 0x1e, 0x20));
        TRY(update(h, 0x15, 0x20, 0x20));
    }
    if (c.mode & LIOT_CODEC_RECORD) {
        TRY(update(h, 0x10, 0xc0, 0xc0));
        TRY(update(h, 0x21, 0xc0, 0xc0));
    }
    return 0;
}
static int init(liot_codec_handle_t h)
{
    liot_codec_config_t c;
    uint32_t mclk;
    TRY(configuration(h, &c, &mclk));
    /* Only the upstream fixed 256fs profile is ported. Its PLL sequence
     * is retained verbatim; qualification on the target clock is required.
     * Keep this experimental driver opt-in until hardware verification.
     */
    if (!c.sample_rate_hz || mclk / c.sample_rate_hz != 256 ||
        mclk % c.sample_rate_hz) return -ENOTSUP;
    static const struct reg_value s[] = {
        {0x00,0x3f},{0x00,0x03},{0x01,0x7f}
    };
    TRY(SEQUENCE(h, s));
    TRY(update(h, 0x0f, 0x80, 0)); /* MCU is clock master. */
    static const struct reg_value setup[] = {
        {0x6f,0xa0},{0x72,0x41},{0x09,0x01},{0x0c,0x22},
        {0x0d,0x2e},{0x0e,0xc6},{0x0a,0x3a},{0x0b,0x07},{0x09,0x41}
    };
    TRY(SEQUENCE(h, setup));
    TRY(update(h, 0x0f, 0x1f, 4));
    static const struct reg_value analog[] = {
        {0x06,0x01},{0x07,0x00},{0x24,0x08},{0x36,0x20},
        {0x12,0x30},{0x13,0x20},{0x10,0x0c},{0x11,0x0c},
        {0x21,0x50},{0x22,0xff},{0x21,0x14},{0x22,0x00},
        {0x08,0x21},{0x00,0x80},{0x25,0x00},
        {0x14,0x8a},{0x15,0x40},{0x1a,0xa0},{0x1b,0x19},
        {0x1c,0x90},{0x1d,0x01},{0x1f,0x00},{0x1e,0x20},
        {0x28,0x00},{0x25,0x00},{0x38,0xc0},{0x37,0x30},
        {0x6d,0x60},{0x71,0x05},{0x73,0x70},
        {0x1d,0x02},{0x1c,0x90},{0x1d,0x02},{0x1f,0x00},
        {0x1e,0x20},{0x21,0x14},{0x37,0x00}
    };
    TRY(SEQUENCE(h, analog));
    /* Init must leave BOTH converters stopped, including the direction
     * not selected by the application. */
    TRY(update(h, 0x10, 0xc0, 0xc0));
    TRY(update(h, 0x21, 0xc0, 0xc0));
    TRY(update(h, 0x15, 0x20, 0x20));
    TRY(update(h, 0x1a, 0x28, 0x08));
    TRY(wr(h, 0x1d, 0x12));
    return stop(h);
}
static int start(liot_codec_handle_t h)
{
    liot_codec_config_t c;
    uint32_t mclk;
    TRY(configuration(h, &c, &mclk));
    TRY(mute(h, true));
    if (c.mode & LIOT_CODEC_RECORD) {
        TRY(update(h, 0x21, 0xc0, 0));
        TRY(update(h, 0x10, 0xc0, 0));
    }
    if (c.mode & LIOT_CODEC_PLAYBACK) {
        TRY(update(h, 0x1a, 0x08, 0x08));
        TRY(update(h, 0x1a, 0x20, 0));
        TRY(wr(h, 0x1d, 0x12));
        TRY(wr(h, 0x1e, 0x20));
        TRY(update(h, 0x15, 0x20, 0));
        TRY(update(h, 0x1a, 0x20, 0x20));
        TRY(update(h, 0x1a, 0x08, 0));
        TRY(wr(h, 0x1d, 0x02));
        TRY(wr(h, 0x1e, 0xa0));
    }
    return 0; /* Service restores volume/gain before removing mute. */
}
static int deinit(liot_codec_handle_t h)
{
    int ret = stop(h);
    int reset = wr(h, 0x00, 0x7f);
    return ret < 0 ? ret : reset;
}
static int volume(liot_codec_handle_t h, uint8_t percent)
{
    if (percent > 100) return -EINVAL;
    /* Linear dB curve -96..0 dB, 0.5 dB per register step. */
    return wr(h, 0x38, (uint8_t)((192U * (100U - percent) + 50U) / 100U));
}
static int gain(liot_codec_handle_t h, float db)
{
    for (unsigned i = 0; i < 8; ++i)
        if (db == (float)(i * 3)) return wr(h, 0x22, (uint8_t)(i | (i << 4)));
    return -ENOTSUP;
}
const liot_hal_codecDev_t liot_codecDev_ES8374 = {
    .func = { .init=init, .deinit=deinit, .start=start, .stop=stop,
              .set_volume=volume, .set_mute=mute, .set_mic_gain=gain },
    .info = { .id=0x8374, .name="ES8374", .mode_mask=LIOT_CODEC_DUPLEX }
};
