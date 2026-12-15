#ifndef AUDIO_RECORDER_STORE_H
#define AUDIO_RECORDER_STORE_H

#include "audio_recorder_state.h"

#ifndef AUDIO_RECORDER_STORE_BYTES
#define AUDIO_RECORDER_STORE_BYTES 0x200000U
#endif
#define AUDIO_RECORDER_SLOT_BYTES 0x40000U
#define AUDIO_RECORDER_DATA_OFFSET 0x1000U

/* Offsets relative to the recording partition. Serialize all calls: append may
 * run on a dedicated writer, joined before finish/abort or history operations.
 * Synchronous callbacks return 0 or negative errno. No implicit formatting.
 */
struct audio_recorder_store_io
{
    void *context;
    int (*read)(void *context, uint32_t offset, void *data, size_t size);
    int (*write)(void *context, uint32_t offset, const void *data, size_t size);
    int (*erase)(void *context, uint32_t offset, size_t size);
    void (*yield)(void *context);
};

struct audio_recorder_entry
{
    struct audio_recorder_clip clip;
    uint32_t length;
    uint32_t crc;
    uint8_t slot;
};

struct audio_recorder_store
{
    struct audio_recorder_store_io io;
    struct audio_recorder_entry entries[AUDIO_RECORDER_MAX_CLIPS];
    uint8_t slot_kind[AUDIO_RECORDER_MAX_CLIPS];
    uint8_t count;
    uint32_t max_id;
    uint32_t pending_id;
    uint32_t pending_length;
    uint32_t pending_crc;
    int pending_slot;
    int prepared_slot;
    int preparing_slot;
    uint32_t prepare_offset;
    int stream_slot;
    int stream_error;
    uint32_t stream_id;
    uint32_t stream_length;
    uint32_t stream_crc;
    uint32_t stream_erased_until;
};

struct audio_recorder_reader {
    struct audio_recorder_store *store;
    struct audio_recorder_entry entry;
};
/* Serialized with writes/deletes; no full-clip allocation. Caller verifies the
 * CRC across all blocks before starting playback. */
int audio_recorder_reader_open(struct audio_recorder_store *, uint32_t id,
                               struct audio_recorder_reader *);
int audio_recorder_reader_read(struct audio_recorder_reader *, uint32_t offset,
                               void *data, size_t size);
/* Retry the same verified-prefix transaction without erasing/recreating it. */
int audio_recorder_store_resume(struct audio_recorder_store *);
bool audio_recorder_store_is_committed_header(const void *, size_t);
uint32_t audio_recorder_crc32(uint32_t previous, const void *data, size_t size);
int audio_recorder_store_init(struct audio_recorder_store *store,
                              const struct audio_recorder_store_io *io);
uint8_t audio_recorder_store_free(const struct audio_recorder_store *store);
/* One bounded idle operation: verify 512 bytes or erase one 4 KiB sector.
 * 0 = prepared, -EAGAIN = more work, -ENOSPC = no free slot. No valid or
 * unknown clip is erased. RAM-only preparation state survives other store calls.
 */
int audio_recorder_store_prepare_next(struct audio_recorder_store *store);
/* begin consumes a prepared slot, or completes preparation on the Flash worker.
 * append writes and verifies sequential
 * PCM; finish writes only the final header/commit. Until then no clip is visible.
 * abort retains a reclaimable reservation; it does not commit partial audio.
 */
int audio_recorder_store_begin(struct audio_recorder_store *store);
/* Reclaimed slots erase just their header now, then one payload sector on
 * demand. Fully prepared slots still skip all erases. Unknown data is preserved. */
int audio_recorder_store_begin_stream(struct audio_recorder_store *store);
int audio_recorder_store_append(struct audio_recorder_store *store, const void *pcm, size_t size);
int audio_recorder_store_finish(struct audio_recorder_store *store, uint32_t *id);
void audio_recorder_store_abort(struct audio_recorder_store *store);
int audio_recorder_store_save(struct audio_recorder_store *store, const void *pcm,
                              size_t size, uint32_t *id);
/* Read and verify complete PCM before playback; caller owns the buffer. */
int audio_recorder_store_load(struct audio_recorder_store *store, uint32_t id,
                              void *pcm, size_t capacity, size_t *size);
/* Persistently invalidate one clip; reclaim during idle preparation or the next
 * save. No erase of other clips or unknown data. */
int audio_recorder_store_delete(struct audio_recorder_store *store, uint32_t id);

#endif
