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


void audio_recorder_pcm_reset(struct audio_recorder_pcm_accumulator *a)
{
    memset(a, 0, sizeof(*a));
    a->stats.minimum = INT16_MAX;
    a->stats.maximum = INT16_MIN;
}
void audio_recorder_pcm_update(struct audio_recorder_pcm_accumulator *a, const void *pcm, size_t size)
{
    const uint8_t *bytes = pcm;
    struct audio_recorder_pcm_stats *s = &a->stats;
    for (size_t i = 0; i + 1 < size; i += 2) {
        int32_t v = (int16_t)((uint16_t)bytes[i] | (uint16_t)bytes[i+1] << 8);
        uint32_t amplitude = v < 0 ? -v : v;
        if (v < s->minimum) s->minimum = v;
        if (v > s->maximum) s->maximum = v;
        if (amplitude > s->peak) s->peak = amplitude;
        s->nonzero += v != 0;
        s->clipped += v == INT16_MIN || v == INT16_MAX;
        ++s->samples;
        a->sum += v;
        a->squares += (uint64_t)((int64_t)v * v);
    }
}
void audio_recorder_pcm_finish(struct audio_recorder_pcm_accumulator *a)
{
    uint64_t n = a->stats.samples;
    if (!n) return;
    a->stats.mean = a->sum / (int64_t)n;
    uint64_t abs_sum = a->sum < 0 ? -a->sum : a->sum;
    a->stats.ac_rms = audio_recorder_isqrt((a->squares*n - abs_sum*abs_sum) / (n*n));
}
int audio_recorder_pcm_analyze(const void *pcm, size_t size, struct audio_recorder_pcm_stats *stats)
{
    if (!pcm || !stats || !size || size % 2 || size > AUDIO_RECORDER_PCM_BYTES) return -EINVAL;
    struct audio_recorder_pcm_accumulator a;
    audio_recorder_pcm_reset(&a);
    audio_recorder_pcm_update(&a, pcm, size);
    audio_recorder_pcm_finish(&a);
    *stats = a.stats;
    return 0;
}
