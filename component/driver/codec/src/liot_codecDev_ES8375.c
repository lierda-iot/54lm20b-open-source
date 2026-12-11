/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * ES8375 OpenSDK device adapter.
 * Register initialization, shutdown and clock coefficients adapted from
 * Linux sound/soc/codecs/es8375.c by Michael Zhang / Everest Semiconductor.
 * Copyright Everest Semiconductor Co., Ltd.
 * Pinned sources, license and supported profile: ../ES8375_SOURCE.md.
 */
#include <errno.h>
#include "liot_codecDev.h"

enum liot_es8375_register
{
    LIOT_ES8375_RESET = 0x00,
    LIOT_ES8375_MCLK_SELECT = 0x01,
    LIOT_ES8375_CLOCK2 = 0x02,
    LIOT_ES8375_CLOCK3 = 0x03,
    LIOT_ES8375_CLOCK4 = 0x04,
    LIOT_ES8375_CLOCK10 = 0x0a,
    LIOT_ES8375_CSM1 = 0x0f,
    LIOT_ES8375_CSM2 = 0x10,
    LIOT_ES8375_SDP = 0x15,
    LIOT_ES8375_SDP2 = 0x16,
    LIOT_ES8375_ADC1 = 0x17,
    LIOT_ES8375_ADC_OSR_GAIN = 0x19,
    LIOT_ES8375_ADC_VOLUME = 0x1a,
    LIOT_ES8375_DAC_VOLUME = 0x21,
    LIOT_ES8375_SYSTEM2 = 0xf9,
    LIOT_ES8375_ID_HIGH = 0xfd,
    LIOT_ES8375_ID_LOW = 0xfe,
};

struct liot_es8375_reg_value
{
    uint8_t reg;
    uint8_t value;
};

static int liot_es8375_write(liot_codec_handle_t handle, uint8_t reg, uint8_t value)
{
    return liot_hal_codec_write_reg(handle, reg, value);
}

static int liot_es8375_update(liot_codec_handle_t handle, uint8_t reg, uint8_t mask, uint8_t bits)
{
    uint8_t value;
    int ret = liot_hal_codec_read_reg(handle, reg, &value);

    if (ret != 0)
    {
        return ret;
    }
    return liot_es8375_write(handle, reg, (value & (uint8_t)~mask) | (bits & mask));
}

static int liot_es8375_sequence(liot_codec_handle_t handle,
                                const struct liot_es8375_reg_value *sequence, size_t count)
{
    for (size_t i = 0; i < count; ++i)
    {
        int ret = liot_es8375_write(handle, sequence[i].reg, sequence[i].value);

        if (ret != 0)
        {
            return ret;
        }
    }
    return 0;
}

static int liot_es8375_configuration(liot_codec_handle_t handle, liot_codec_config_t *config)
{
    uint32_t mclk;
    int ret = liot_hal_codec_get_config(handle, config, &mclk);

    if (ret != 0)
    {
        return ret;
    }
    if (config->mode != LIOT_CODEC_RECORD && config->mode != LIOT_CODEC_PLAYBACK &&
        config->mode != LIOT_CODEC_DUPLEX)
    {
        return -EINVAL;
    }
    /* Limit the port to the exact AMIC clock row used by this recorder.
     * The upstream row's dvdd_vol=2 accepts either interface voltage group.
     */
    if (config->sample_rate_hz != 8000U || mclk != 4096000U ||
        config->sample_bits != 16U || config->slot_bits != 16U || config->channels != 2U)
    {
        return -ENOTSUP;
    }
    return 0;
}

static int liot_es8375_identify(liot_codec_handle_t handle)
{
    uint8_t high, low;
    int ret = liot_hal_codec_read_reg(handle, LIOT_ES8375_ID_HIGH, &high);

    if (ret != 0)
    {
        return ret;
    }
    if (high != 0x83)
    {
        return -ENODEV;
    }
    ret = liot_hal_codec_read_reg(handle, LIOT_ES8375_ID_LOW, &low);
    if (ret != 0)
    {
        return ret;
    }
    return low == 0x75 ? 0 : -ENODEV;
}

static int liot_es8375_mute(liot_codec_handle_t handle, bool muted)
{
    /* DAC serial-input mute is separate from ADC serial-output mute. */
    return liot_es8375_update(handle, LIOT_ES8375_SDP, 0x40, muted ? 0x40 : 0);
}

static int liot_es8375_stop(liot_codec_handle_t handle)
{
    /* Attempt all three safe-state operations even if one bus transaction
     * fails. The service stops MCU clocks only after this callback returns.
     */
    int ret = liot_es8375_mute(handle, true);
    int adc = liot_es8375_update(handle, LIOT_ES8375_SDP2, 0x20, 0x20);
    int standby = liot_es8375_write(handle, LIOT_ES8375_CSM1, 0x96);

    return ret != 0 ? ret : adc != 0 ? adc : standby;
}

static int liot_es8375_init(liot_codec_handle_t handle)
{
    liot_codec_config_t config;
    int ret = liot_es8375_configuration(handle, &config);

    if (ret == 0)
    {
        ret = liot_es8375_identify(handle);
    }
    if (ret != 0)
    {
        return ret;
    }
    /* Manufacturer startup sequence, split at its 80 ms settling interval. */
    static const struct liot_es8375_reg_value charge[] = {
        {0x0a, 0x95}, {0x03, 0x48}, {0x0e, 0x18}, {0x04, 0x02}, {0x05, 0x05},
        {0x0f, 0x82}, {0x11, 0x10}, {0x12, 0x10}, {0x25, 0x2f}, {0x28, 0xec},
        {0x29, 0xe0}, {0x2d, 0xfe}, {0x2e, 0xb8}, {0x30, 0x05}, {0x31, 0xcc},
        {0xf9, 0x03}, {0x02, 0x16}, {0x00, 0x00},
    };
    ret = liot_es8375_sequence(handle, charge, sizeof(charge) / sizeof(charge[0]));
    if (ret != 0)
    {
        return ret;
    }
    liot_hal_codec_delay_ms(80);
    static const struct liot_es8375_reg_value bias[] = {
        {0x03, 0x08}, {0x0f, 0x86}, {0x04, 0x0b}, {0x05, 0x00}, {0x06, 0x31},
        {0x07, 0x11}, {0x08, 0x1f}, {0x09, 0x00}, {0x19, 0x1f}, {0x18, 0x00},
        {0x20, 0x00}, {0x27, 0x88}, {0x29, 0xe3}, {0x32, 0xf0}, {0x37, 0x40},
        {0x02, 0xfe},
    };
    ret = liot_es8375_sequence(handle, bias, sizeof(bias) / sizeof(bias[0]));
    if (ret != 0)
    {
        return ret;
    }
    /* Exact upstream 512fs / 4.096 MHz / 8 kHz clock row (AMIC). */
    static const struct liot_es8375_reg_value format[] = {
        {0x04, 0x1d}, {0x05, 0x03}, {0x06, 0x35}, {0x07, 0x11}, {0x08, 0x1f},
        {0x09, 0x00}, {0x0a, 0x95}, {0x0b, 0x07}, {0x19, 0x1f},
        {0x1a, 0xbf}, /* ADC digital volume: 0 dB, -95.5 + 0.5 * 191. */
        {0x21, 0x00}, /* Minimum DAC volume until the service applies settings. */
    };
    ret = liot_es8375_sequence(handle, format, sizeof(format) / sizeof(format[0]));
    if (ret == 0)
    {
        ret = liot_es8375_update(handle, LIOT_ES8375_RESET, 0x80, 0); /* MCU provides clocks. */
    }
    if (ret == 0)
    {
        ret = liot_es8375_update(handle, LIOT_ES8375_MCLK_SELECT, 0x80, 0); /* MCLK pin. */
    }
    if (ret == 0)
    {
        ret = liot_es8375_update(handle, LIOT_ES8375_ADC1, 0x80, 0); /* Analog microphone. */
    }
    if (ret == 0)
    {
        ret = liot_es8375_update(handle, LIOT_ES8375_SDP, 0x7f, 0x4c); /* LE16 I2S, DAC muted. */
    }
    if (ret == 0)
    {
        ret = liot_es8375_stop(handle);
    }
    return ret;
}

static int liot_es8375_start(liot_codec_handle_t handle)
{
    liot_codec_config_t config;
    int ret = liot_es8375_configuration(handle, &config);

    if (ret == 0)
    {
        ret = liot_es8375_mute(handle, true);
    }
    if (ret == 0)
    {
        ret = liot_es8375_update(handle, LIOT_ES8375_SDP2, 0x20, 0x20);
    }
    if (ret == 0)
    {
        ret = liot_es8375_write(handle, LIOT_ES8375_CSM1, 0xa6);
    }
    if (ret == 0 && (config.mode & LIOT_CODEC_RECORD) != 0)
    {
        ret = liot_es8375_update(handle, LIOT_ES8375_SDP2, 0x20, 0);
    }
    /* Playback remains muted; service applies saved volume, then saved mute. */
    return ret;
}

static int liot_es8375_volume(liot_codec_handle_t handle, uint8_t percent)
{
    if (percent > 100U)
    {
        return -EINVAL;
    }
    /* Register increases with gain: -95.5..0 dB, 0.5 dB/step. */
    uint8_t value = (uint8_t)((191U * percent + 50U) / 100U);

    return liot_es8375_write(handle, LIOT_ES8375_DAC_VOLUME, value);
}

static int liot_es8375_gain(liot_codec_handle_t handle, float db)
{
    /* This adjusts digital ADC OSR gain, not the analog PGA or the DMIC gain.
     * Comparisons also reject NaN/Inf before the integer conversion.
     */
    if (!(db >= -31.0f && db <= 32.0f))
    {
        return -ENOTSUP;
    }
    int value = (int)db;

    if ((float)value != db)
    {
        return -ENOTSUP;
    }
    return liot_es8375_write(handle, LIOT_ES8375_ADC_OSR_GAIN, (uint8_t)(value + 31));
}

static int liot_es8375_deinit(liot_codec_handle_t handle)
{
    liot_codec_config_t config;
    int ret = liot_es8375_configuration(handle, &config);

    if (ret == 0)
    {
        ret = liot_es8375_identify(handle);
    }
    if (ret != 0)
    {
        /* Service also calls deinit after failed init. Never program another
         * chip if that failure was an ID/format/probe rejection.
         */
        return ret;
    }
    ret = liot_es8375_stop(handle);
    static const struct liot_es8375_reg_value shutdown[] = {
        {0x0f, 0x3c}, {0x03, 0x48}, {0x10, 0x80}, {0x0f, 0x3e},
        {0x0a, 0x15}, {0xf9, 0x0c}, {0x00, 0x00}, {0x10, 0x00},
    };

    for (size_t i = 0; i < sizeof(shutdown) / sizeof(shutdown[0]); ++i)
    {
        int result = liot_es8375_write(handle, shutdown[i].reg, shutdown[i].value);

        if (ret == 0)
        {
            ret = result;
        }
    }
    return ret;
}

const liot_hal_codecDev_t liot_codecDev_ES8375 = {
    .func = {
        .init = liot_es8375_init,
        .deinit = liot_es8375_deinit,
        .start = liot_es8375_start,
        .stop = liot_es8375_stop,
        .set_volume = liot_es8375_volume,
        .set_mute = liot_es8375_mute,
        .set_mic_gain = liot_es8375_gain,
    },
    .info = {.id = 0x8375, .name = "ES8375", .mode_mask = LIOT_CODEC_DUPLEX},
};
