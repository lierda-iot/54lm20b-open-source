#include "audio_recorder_diagnostics.h"
#include "audio_recorder_state.h"

#include <errno.h>
#include <string.h>

static uint32_t audio_recorder_isqrt(uint64_t value)
{
    uint64_t result = 0, bit = UINT64_C(1) << 62;

    while (bit > value) bit >>= 2;
    while (bit != 0)
    {
        if (value >= result + bit)
        {
            value -= result + bit;
            result = (result >> 1) + bit;
        }
        else result >>= 1;
        bit >>= 2;
    }
    return (uint32_t)result;
}

int audio_recorder_pcm_analyze(const void *pcm, size_t size, struct audio_recorder_pcm_stats *stats)
{
    if (pcm == NULL || stats == NULL || size == 0 || size % 2 != 0 || size > AUDIO_RECORDER_RAM_BYTES)
        return -EINVAL;
    const uint8_t *bytes = pcm;
    int64_t sum = 0;
    uint64_t squares = 0;

    memset(stats, 0, sizeof(*stats));
    stats->samples = (uint32_t)(size / 2U);
    stats->minimum = INT16_MAX;
    stats->maximum = INT16_MIN;
    for (size_t i = 0; i < size; i += 2)
    {
        int32_t sample = (int16_t)((uint16_t)bytes[i] | (uint16_t)bytes[i + 1] << 8);
        uint32_t amplitude = (uint32_t)(sample < 0 ? -sample : sample);

        if (sample < stats->minimum) stats->minimum = (int16_t)sample;
        if (sample > stats->maximum) stats->maximum = (int16_t)sample;
        if (amplitude > stats->peak) stats->peak = amplitude;
        stats->nonzero += sample != 0;
        stats->clipped += sample == INT16_MIN || sample == INT16_MAX;
        sum += sample;
        squares += (uint64_t)((int64_t)sample * sample);
    }
    stats->mean = (int32_t)(sum / stats->samples);
    uint64_t absolute_sum = (uint64_t)(sum < 0 ? -sum : sum);
    uint64_t count = stats->samples;

    /* At most 120000 S16 samples: both products fit uint64_t, even at full
     * scale. Subtract DC before taking RMS; a constant nonzero bus is silence. */
    stats->ac_rms = audio_recorder_isqrt((squares * count - absolute_sum * absolute_sum) / (count * count));
    return 0;
}
