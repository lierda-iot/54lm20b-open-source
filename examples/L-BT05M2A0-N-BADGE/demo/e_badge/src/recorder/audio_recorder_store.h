#ifndef AUDIO_RECORDER_STORE_H
#define AUDIO_RECORDER_STORE_H
#include "audio_recorder_state.h"

#define AUDIO_RECORDER_STORE_BYTES AUDIO_RECORDER_PARTITION_BYTES
#define AUDIO_RECORDER_BLOCK_BYTES 4096U
#define AUDIO_RECORDER_BLOCK_COUNT (AUDIO_RECORDER_STORE_BYTES / AUDIO_RECORDER_BLOCK_BYTES)
/* Only used to recognize old ACR1/ACR2 recordings. New clips use block chains. */
#define AUDIO_RECORDER_SLOT_BYTES 0x40000U
#define AUDIO_RECORDER_DATA_OFFSET 0x1000U
#define AUDIO_RECORDER_BLOCK_HEADER 32U
#define AUDIO_RECORDER_HEAD_HEADER 64U
#define AUDIO_RECORDER_NO_BLOCK UINT16_MAX

struct audio_recorder_store_io {
    void *context;
    int (*read)(void *, uint32_t offset, void *, size_t);
    int (*write)(void *, uint32_t offset, const void *, size_t);
    int (*erase)(void *, uint32_t offset, size_t);
    void (*yield)(void *);
};
enum audio_recorder_format { AUDIO_RECORDER_FORMAT_PCM, AUDIO_RECORDER_FORMAT_OPUS };
struct audio_recorder_entry {
    struct audio_recorder_clip clip;
    uint32_t length, pcm_bytes, crc;
    uint16_t slot; /* First 4 KiB block (also for legacy entries). */
    uint8_t format;
    bool legacy;
};
/* All calls are serialized. The capture worker joins the Flash consumer before
 * touching the index. Scan scratch lives here, not on a small thread stack.
 * Directory capacity is the physical maximum: one clip needs >= one block.
 */
struct audio_recorder_store {
    struct audio_recorder_store_io io;
    struct audio_recorder_entry entries[AUDIO_RECORDER_INDEX_CAPACITY];
    struct audio_recorder_entry scan_entries[AUDIO_RECORDER_INDEX_CAPACITY];
    uint8_t block_kind[AUDIO_RECORDER_BLOCK_COUNT], scan_kind[AUDIO_RECORDER_BLOCK_COUNT];
    uint32_t scan_ids[AUDIO_RECORDER_BLOCK_COUNT];
    uint16_t scan_seq[AUDIO_RECORDER_BLOCK_COUNT], scan_next[AUDIO_RECORDER_BLOCK_COUNT];
    uint16_t stream_blocks[AUDIO_RECORDER_BLOCK_COUNT];
    uint16_t count, stream_block_count;
    uint32_t max_id, legacy_music_bytes;
    int pending_slot, prepared_slot, stream_slot, stream_error, pending_next;
    uint32_t stream_id, stream_length, stream_crc, stream_pcm_bytes, stream_cursor;
    enum audio_recorder_format stream_format;
};
struct audio_recorder_reader {
    struct audio_recorder_store *store;
    struct audio_recorder_entry entry;
    uint16_t block, ordinal; /* Sequential-read cursor; rewinds safely. */
};
struct audio_recorder_store_stats {
    uint32_t payload_bytes, pcm_bytes, free_bytes, legacy_music_bytes;
    uint16_t free_blocks, live_blocks, unknown_blocks, active_blocks, reclaimable_blocks;
    uint16_t pcm_clips, opus_clips;
};
uint32_t audio_recorder_crc32(uint32_t, const void *, size_t);
int audio_recorder_store_init(struct audio_recorder_store *, const struct audio_recorder_store_io *);
uint32_t audio_recorder_store_free_bytes(const struct audio_recorder_store *);
/* Capacity of a fresh clip's encoded stream, including its descriptor/packets. */
uint32_t audio_recorder_store_payload_capacity(const struct audio_recorder_store *);
bool audio_recorder_store_nearly_full(uint32_t free_bytes);
void audio_recorder_store_stats(const struct audio_recorder_store *, struct audio_recorder_store_stats *);
/* Explicit user consent is required. Erases only UNKNOWN blocks; active,
 * indexed and protected committed blocks are never touched. No auto-format. */
int audio_recorder_store_reclaim_unknown(struct audio_recorder_store *);
int audio_recorder_store_prepare_next(struct audio_recorder_store *);
int audio_recorder_store_begin(struct audio_recorder_store *);
int audio_recorder_store_begin_stream(struct audio_recorder_store *);
int audio_recorder_store_begin_opus(struct audio_recorder_store *);
/* Partial appends retain a verified prefix. Retry the same entire call: the
 * adapter tracks stream_length and supplies only the not-yet-verified suffix. */
int audio_recorder_store_append(struct audio_recorder_store *, const void *, size_t);
int audio_recorder_store_resume(struct audio_recorder_store *);
int audio_recorder_store_finish(struct audio_recorder_store *, uint32_t *id);
int audio_recorder_store_finish_opus(struct audio_recorder_store *, uint32_t pcm_bytes, uint32_t *id);
void audio_recorder_store_abort(struct audio_recorder_store *);
int audio_recorder_store_save(struct audio_recorder_store *, const void *, size_t, uint32_t *id);
int audio_recorder_store_delete(struct audio_recorder_store *, uint32_t id);
int audio_recorder_reader_open(struct audio_recorder_store *, uint32_t id, struct audio_recorder_reader *);
int audio_recorder_reader_read(struct audio_recorder_reader *, uint32_t offset, void *, size_t);
int audio_recorder_store_load(struct audio_recorder_store *, uint32_t id, void *, size_t capacity, size_t *size);
bool audio_recorder_store_is_committed_header(const void *, size_t);
/* Protect fixed-slot clips and allocated ACR3 blocks during partition changes. */
bool audio_recorder_store_is_recording_header(const void *, size_t);
#endif
