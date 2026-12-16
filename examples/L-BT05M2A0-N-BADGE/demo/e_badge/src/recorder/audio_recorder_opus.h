/* SPDX-License-Identifier: Apache-2.0 */
#ifndef AUDIO_RECORDER_OPUS_H
#define AUDIO_RECORDER_OPUS_H

#include "audio_recorder_store.h"

#define AUDIO_RECORDER_OPUS_FRAME_SAMPLES 160U
#define AUDIO_RECORDER_OPUS_FRAME_BYTES 320U
#define AUDIO_RECORDER_OPUS_BITRATE 16000U
#define AUDIO_RECORDER_OPUS_PACKET_MAX 256U
#define AUDIO_RECORDER_OPUS_PACKET_BYTES 48U /* 40 CBR payload + 8 packet header */
#define AUDIO_RECORDER_OPUS_SCRATCH_BYTES 120000U
#ifndef AUDIO_RECORDER_OPUS_COMPLEXITY
#define AUDIO_RECORDER_OPUS_COMPLEXITY 1
#endif

/* One serialized codec under the e_badge audio workspace lease. State and
 * scratch use caller-owned memory; recording and decoding never coexist.
 * The pending packet survives a failed write: NEVER re-encode it on Retry.
 */
struct audio_recorder_opus {
    void *state;
    uint8_t *scratch;
    bool record, header_written, failed;
    uint16_t lookahead;
    uint32_t input_samples, coded_samples, pending_offset;
    uint16_t pending_bytes, pending_samples;
    uint8_t packet[8U + AUDIO_RECORDER_OPUS_PACKET_MAX];
    int16_t pcm[AUDIO_RECORDER_OPUS_FRAME_SAMPLES];
    uint32_t read_offset, output_bytes, skip;
    uint16_t pcm_position, pcm_count;
    /* Optional platform clock; only the codec owner writes these metrics. */
    uint64_t (*clock_us)(void);
    uint64_t encode_us_total;
    uint32_t encode_us_max, encode_calls;
};

size_t audio_recorder_opus_workspace_bytes(void);
uint32_t audio_recorder_opus_capture_budget(uint32_t payload_capacity, unsigned lookahead);
int audio_recorder_opus_start(struct audio_recorder_opus *, void *workspace, size_t bytes, bool record);
int audio_recorder_opus_append(struct audio_recorder_opus *, struct audio_recorder_store *,
                               const void *pcm, size_t bytes);
/* Pad/drain the encoder delay. Safe to call again after a storage failure. */
int audio_recorder_opus_finish(struct audio_recorder_opus *, struct audio_recorder_store *);
int audio_recorder_opus_validate(struct audio_recorder_reader *, bool (*cancelled)(void *), void *);
int audio_recorder_opus_open(struct audio_recorder_opus *, struct audio_recorder_reader *);
int audio_recorder_opus_read(struct audio_recorder_opus *, struct audio_recorder_reader *,
                             uint32_t offset, void *pcm, size_t bytes);

#endif
