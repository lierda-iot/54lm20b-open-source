#ifndef AUDIO_RECORDER_DIAGNOSTICS_H
#define AUDIO_RECORDER_DIAGNOSTICS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum audio_recorder_audio_source { AUDIO_RECORDER_AUDIO_NONE, AUDIO_RECORDER_AUDIO_CAPTURE,
                                    AUDIO_RECORDER_AUDIO_CLIP };

struct audio_recorder_pcm_stats
{
    uint32_t samples, peak, ac_rms, nonzero, clipped;
    int32_t mean;
    int16_t minimum, maximum;
};

struct audio_recorder_audio_diagnostic
{
    enum audio_recorder_audio_source source;
    uint32_t clip_id;
    struct audio_recorder_pcm_stats pcm;
    uint32_t tx_bytes, dma_bytes;
    int codec_result;
    bool valid;
};

struct audio_recorder_pcm_accumulator {
    struct audio_recorder_pcm_stats stats;
    int64_t sum;
    uint64_t squares;
};
void audio_recorder_pcm_reset(struct audio_recorder_pcm_accumulator *);
void audio_recorder_pcm_update(struct audio_recorder_pcm_accumulator *, const void *, size_t);
void audio_recorder_pcm_finish(struct audio_recorder_pcm_accumulator *);
int audio_recorder_pcm_analyze(const void *pcm, size_t size, struct audio_recorder_pcm_stats *stats);

#endif
