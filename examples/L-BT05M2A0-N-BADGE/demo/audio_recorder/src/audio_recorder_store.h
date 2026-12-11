#ifndef AUDIO_RECORDER_STORE_H
#define AUDIO_RECORDER_STORE_H

#include "audio_recorder_state.h"

#define AUDIO_RECORDER_STORE_BYTES 0x400000U
#define AUDIO_RECORDER_SLOT_BYTES 0x40000U
#define AUDIO_RECORDER_DATA_OFFSET 0x1000U

/* Offsets relative to the recording partition. Worker owns all I/O and state.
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
};

uint32_t audio_recorder_crc32(uint32_t previous, const void *data, size_t size);
int audio_recorder_store_init(struct audio_recorder_store *store,
                              const struct audio_recorder_store_io *io);
uint8_t audio_recorder_store_free(const struct audio_recorder_store *store);
int audio_recorder_store_save(struct audio_recorder_store *store, const void *pcm,
                              size_t size, uint32_t *id);
/* Read and verify complete PCM before playback; caller owns the buffer. */
int audio_recorder_store_load(struct audio_recorder_store *store, uint32_t id,
                              void *pcm, size_t capacity, size_t *size);
/* Persistently invalidate one committed clip. Reclaim its PCM slot on the next
 * save; no erase of other clips or unknown data. */
int audio_recorder_store_delete(struct audio_recorder_store *store, uint32_t id);

#endif
