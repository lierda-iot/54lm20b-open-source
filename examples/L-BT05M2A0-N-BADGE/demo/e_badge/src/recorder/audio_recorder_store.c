#include "audio_recorder_store.h"

#include <errno.h>
#include <string.h>

#define AUDIO_RECORDER_MAGIC 0x31524341U /* ACR1 */
#define AUDIO_RECORDER_COMMIT 0x51a7c0deU
#define AUDIO_RECORDER_HEADER 32U
#define AUDIO_RECORDER_RESERVATION_MAGIC 0x53524341U /* ACRS */
#define AUDIO_RECORDER_RESERVATION_OFFSET 32U
enum audio_recorder_slot_kind { AUDIO_RECORDER_EMPTY, AUDIO_RECORDER_PARTIAL,
                                AUDIO_RECORDER_VALID, AUDIO_RECORDER_UNKNOWN };

static uint32_t audio_recorder_get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static void audio_recorder_put32(uint8_t *p, uint32_t value)
{
    for (unsigned int i = 0; i < 4; ++i)
    {
        p[i] = (uint8_t)(value >> (8U * i));
    }
}

uint32_t audio_recorder_crc32(uint32_t previous, const void *data, size_t size)
{
    const uint8_t *bytes = data;
    uint32_t crc = ~previous;

    for (size_t i = 0; i < size; ++i)
    {
        crc ^= bytes[i];
        for (unsigned int bit = 0; bit < 8; ++bit)
        {
            crc = (crc >> 1) ^ (0xedb88320U & (0U - (crc & 1U)));
        }
    }
    return ~crc;
}

static bool audio_recorder_erased(const uint8_t *data, size_t size)
{
    for (size_t i = 0; i < size; ++i)
    {
        if (data[i] != 0xff)
        {
            return false;
        }
    }
    return true;
}

static bool audio_recorder_metadata_valid(const uint8_t *h, uint32_t magic)
{
    uint32_t length = audio_recorder_get32(h + 16);

    return audio_recorder_get32(h) == magic && audio_recorder_get32(h + 4) == 1U &&
           audio_recorder_get32(h + 8) != 0U && audio_recorder_get32(h + 8) != UINT32_MAX &&
           audio_recorder_get32(h + 12) == AUDIO_RECORDER_RATE && length > 0U &&
           length <= AUDIO_RECORDER_PCM_BYTES && length % 2U == 0U &&
           audio_recorder_get32(h + 24) == audio_recorder_crc32(0, h, 24);
}

static bool audio_recorder_header_valid(const uint8_t *h)
{
    return audio_recorder_metadata_valid(h, AUDIO_RECORDER_MAGIC);
}

static void audio_recorder_make_header(uint8_t *h, uint32_t magic, uint32_t id,
                                       uint32_t length, uint32_t crc)
{
    memset(h, 0xff, AUDIO_RECORDER_HEADER);
    audio_recorder_put32(h, magic);
    audio_recorder_put32(h + 4, 1);
    audio_recorder_put32(h + 8, id);
    audio_recorder_put32(h + 12, AUDIO_RECORDER_RATE);
    audio_recorder_put32(h + 16, length);
    audio_recorder_put32(h + 20, crc);
    audio_recorder_put32(h + 24, audio_recorder_crc32(0, h, 24));
}

static int audio_recorder_store_scan(struct audio_recorder_store *store)
{
    uint8_t header[AUDIO_RECORDER_HEADER];
    struct audio_recorder_entry entries[AUDIO_RECORDER_MAX_CLIPS] = {0};
    uint8_t kinds[AUDIO_RECORDER_MAX_CLIPS];
    uint8_t count = 0;
    uint32_t max_id = store->max_id; /* Keep the live watermark when idle reclaim erases a header. */

    for (unsigned int slot = 0; slot < AUDIO_RECORDER_MAX_CLIPS; ++slot)
    {
        int ret = store->io.read(store->io.context, slot * AUDIO_RECORDER_SLOT_BYTES,
                                  header, sizeof(header));
        if (ret != 0)
        {
            return ret;
        }
        if (audio_recorder_header_valid(header))
        {
            uint32_t marker = audio_recorder_get32(header + 28);
            bool committed = marker == AUDIO_RECORDER_COMMIT;

            kinds[slot] = committed ? AUDIO_RECORDER_VALID : AUDIO_RECORDER_PARTIAL;
            /* Keep IDs of committed/deleted clips, including across reboot.
             * A never-committed header (FF marker) does not consume an ID. */
            if (marker != UINT32_MAX && audio_recorder_get32(header + 8) > max_id)
            {
                max_id = audio_recorder_get32(header + 8);
            }
            if (committed)
            {
                struct audio_recorder_entry entry = {
                    .clip = {.id = audio_recorder_get32(header + 8),
                             .duration_ms = audio_recorder_get32(header + 16) * 1000U /
                                            AUDIO_RECORDER_BYTES_PER_SECOND},
                    .length = audio_recorder_get32(header + 16),
                    .crc = audio_recorder_get32(header + 20),
                    .slot = (uint8_t)slot,
                };
                unsigned int position = count;

                while (position > 0U && entries[position - 1U].clip.id < entry.clip.id)
                {
                    entries[position] = entries[position - 1U];
                    --position;
                }
                entries[position] = entry;
                ++count;
            }
        }
        else
        {
            bool empty = audio_recorder_erased(header, sizeof(header));
            uint8_t reservation[AUDIO_RECORDER_HEADER];

            ret = store->io.read(store->io.context,
                                 slot * AUDIO_RECORDER_SLOT_BYTES + AUDIO_RECORDER_RESERVATION_OFFSET,
                                 reservation, sizeof(reservation));
            if (ret != 0)
            {
                return ret;
            }
            if (audio_recorder_metadata_valid(reservation, AUDIO_RECORDER_RESERVATION_MAGIC) &&
                audio_recorder_get32(reservation + 28) == UINT32_MAX)
            {
                /* The primary header is intentionally erased during capture.
                 * A reservation also identifies a torn final-header write. */
                kinds[slot] = AUDIO_RECORDER_PARTIAL;
            }
            else
            {
                /* Retain a payload conflict already found by prepare(). A
                 * header-only rescan cannot establish that its PCM area is empty. */
                kinds[slot] = empty && audio_recorder_erased(reservation, sizeof(reservation)) &&
                              store->slot_kind[slot] != AUDIO_RECORDER_UNKNOWN
                                  ? AUDIO_RECORDER_EMPTY : AUDIO_RECORDER_UNKNOWN;
            }
        }
    }
    /* Prepared slots contain no reservation yet. Any changed header invalidates
     * the volatile shortcut; never trust preparation across reboot or reuse. */
    if (store->prepared_slot >= 0 && kinds[store->prepared_slot] != AUDIO_RECORDER_EMPTY)
    {
        store->prepared_slot = -1;
    }
    if (store->preparing_slot >= 0 &&
        kinds[store->preparing_slot] != store->slot_kind[store->preparing_slot])
    {
        store->preparing_slot = -1;
        store->prepare_offset = 0;
    }
    /* Publish a complete scan only; a read error must not expose half a list. */
    memcpy(store->entries, entries, sizeof(entries));
    memcpy(store->slot_kind, kinds, sizeof(kinds));
    store->count = count;
    store->max_id = max_id;
    return 0;
}

int audio_recorder_store_init(struct audio_recorder_store *store,
                              const struct audio_recorder_store_io *io)
{
    if (store == NULL || io == NULL || io->read == NULL || io->write == NULL || io->erase == NULL)
    {
        return -EINVAL;
    }
    memset(store, 0, sizeof(*store));
    store->io = *io;
    store->pending_slot = -1;
    store->prepared_slot = -1;
    store->preparing_slot = -1;
    store->stream_slot = -1;
    return audio_recorder_store_scan(store);
}

uint8_t audio_recorder_store_free(const struct audio_recorder_store *store)
{
    uint8_t free_slots = 0;

    for (unsigned int i = 0; i < AUDIO_RECORDER_MAX_CLIPS; ++i)
    {
        if (store->slot_kind[i] == AUDIO_RECORDER_EMPTY || store->slot_kind[i] == AUDIO_RECORDER_PARTIAL)
        {
            ++free_slots;
        }
    }
    return free_slots;
}

static void audio_recorder_store_yield(const struct audio_recorder_store *store)
{
    if (store->io.yield != NULL)
    {
        store->io.yield(store->io.context);
    }
}

int audio_recorder_store_prepare_next(struct audio_recorder_store *store)
{
    if (store == NULL)
    {
        return -EINVAL;
    }
    if (store->stream_slot >= 0 || store->pending_slot >= 0)
    {
        /* Resolve an ambiguous commit through save/begin before idle reclaim. */
        return -EBUSY;
    }
    if (store->prepared_slot >= 0)
    {
        return 0;
    }
    if (store->preparing_slot < 0)
    {
        /* Prefer unused slots to avoid recycling a deleted slot while unused
         * Flash remains. Each step yields ownership back to the command loop. */
        for (unsigned int kind = AUDIO_RECORDER_EMPTY; kind <= AUDIO_RECORDER_PARTIAL; ++kind)
        {
            for (unsigned int slot = 0; slot < AUDIO_RECORDER_MAX_CLIPS; ++slot)
            {
                if (store->slot_kind[slot] == kind)
                {
                    store->preparing_slot = (int)slot;
                    store->prepare_offset = 0;
                    break;
                }
            }
            if (store->preparing_slot >= 0)
            {
                break;
            }
        }
        if (store->preparing_slot < 0)
        {
            return -ENOSPC;
        }
    }
    unsigned int slot = (unsigned int)store->preparing_slot;
    uint32_t base = slot * AUDIO_RECORDER_SLOT_BYTES;
    int ret;

    if (store->slot_kind[slot] == AUDIO_RECORDER_PARTIAL)
    {
        /* Header last: preserve the reclaim marker during an interrupted erase. */
        uint32_t offset = (store->prepare_offset + 4096U) % AUDIO_RECORDER_SLOT_BYTES;
        ret = store->io.erase(store->io.context, base + offset, 4096);
        if (ret != 0)
        {
            return ret;
        }
        store->prepare_offset += 4096U;
    }
    else
    {
        uint8_t check[512];

        ret = store->io.read(store->io.context, base + store->prepare_offset, check, sizeof(check));
        if (ret != 0)
        {
            return ret;
        }
        if (!audio_recorder_erased(check, sizeof(check)))
        {
            store->slot_kind[slot] = AUDIO_RECORDER_UNKNOWN;
            store->preparing_slot = -1;
            store->prepare_offset = 0;
            return -EAGAIN;
        }
        store->prepare_offset += sizeof(check);
    }
    if (store->prepare_offset < AUDIO_RECORDER_SLOT_BYTES)
    {
        return -EAGAIN;
    }
    store->slot_kind[slot] = AUDIO_RECORDER_EMPTY;
    store->prepared_slot = (int)slot;
    store->preparing_slot = -1;
    store->prepare_offset = 0;
    return 0;
}

int audio_recorder_store_save(struct audio_recorder_store *store, const void *pcm,
                              size_t size, uint32_t *id)
{
    uint8_t header[AUDIO_RECORDER_HEADER];
    int ret;

    if (store == NULL || pcm == NULL || id == NULL || size == 0U ||
        size > AUDIO_RECORDER_PCM_BYTES || size % 2U != 0U)
    {
        return -EINVAL;
    }
    if (store->stream_slot >= 0)
    {
        return -EBUSY;
    }
    *id = 0;
    uint32_t crc = audio_recorder_crc32(0, pcm, size);

    /* A write can fail after physically programming the commit. Retrying that
     * save must detect success, rather than append the same clip twice. */
    if (store->pending_slot >= 0 && store->pending_length == size && store->pending_crc == crc)
    {
        ret = store->io.read(store->io.context,
                             (uint32_t)store->pending_slot * AUDIO_RECORDER_SLOT_BYTES,
                             header, sizeof(header));
        if (ret != 0)
        {
            return ret;
        }
        if (audio_recorder_header_valid(header) &&
            audio_recorder_get32(header + 28) == AUDIO_RECORDER_COMMIT &&
            audio_recorder_get32(header + 8) == store->pending_id &&
            audio_recorder_get32(header + 20) == crc && audio_recorder_get32(header + 16) == size)
        {
            *id = store->pending_id;
            ret = audio_recorder_store_scan(store);
            if (ret == 0)
            {
                store->pending_slot = -1;
            }
            return ret;
        }
        ret = audio_recorder_store_scan(store);
        if (ret != 0)
        {
            return ret;
        }
    }
    ret = audio_recorder_store_begin(store);
    if (ret == 0)
    {
        ret = audio_recorder_store_append(store, pcm, size);
    }
    if (ret == 0)
    {
        ret = audio_recorder_store_finish(store, id);
    }
    if (ret != 0)
    {
        audio_recorder_store_abort(store);
    }
    return ret;
}

static int audio_recorder_store_begin_impl(struct audio_recorder_store *store, bool lazy)
{
    if (store == NULL)
    {
        return -EINVAL;
    }
    if (store->stream_slot >= 0)
    {
        return -EBUSY;
    }
    /* Recheck persistent state before reclaiming: a prior commit can have
     * succeeded physically even when its transport or directory scan failed. */
    int ret = audio_recorder_store_scan(store);
    if (ret != 0)
    {
        return ret;
    }
    /* The scan resolved any previous physical commit before a new transaction.
     * Same-image Retry is handled by save() before it calls begin(). */
    store->pending_slot = -1;
    uint32_t sequence = store->max_id + 1U;

    if (sequence == UINT32_MAX || sequence == 0U)
    {
        return -EOVERFLOW;
    }
    bool reclaimed = false;
    while (store->prepared_slot < 0) {
        /* EMPTY must still be fully verified, since an erased header alone
         * does not prove ownership of its payload. PARTIAL has valid metadata
         * identifying recorder-owned, deleted/interrupted data. */
        if (lazy) {
            bool have_empty = false;
            for (unsigned i = 0; i < AUDIO_RECORDER_MAX_CLIPS; ++i)
                have_empty |= store->slot_kind[i] == AUDIO_RECORDER_EMPTY;
            if (!have_empty) {
                for (unsigned i = 0; i < AUDIO_RECORDER_MAX_CLIPS; ++i) {
                    if (store->slot_kind[i] != AUDIO_RECORDER_PARTIAL) continue;
                    ret = store->io.erase(store->io.context, i * AUDIO_RECORDER_SLOT_BYTES, 4096U);
                    if (ret) return ret;
                    store->prepared_slot = i;
                    store->preparing_slot = -1;
                    store->prepare_offset = 0;
                    reclaimed = true;
                    break;
                }
                if (reclaimed) break;
            }
        }
        ret = audio_recorder_store_prepare_next(store);
        if (ret && ret != -EAGAIN) return ret;
        audio_recorder_store_yield(store);
    }
    unsigned int slot = (unsigned int)store->prepared_slot;
    store->prepared_slot = -1;
    uint8_t reservation[AUDIO_RECORDER_HEADER];
    uint8_t check[AUDIO_RECORDER_HEADER];
    uint32_t offset = slot * AUDIO_RECORDER_SLOT_BYTES + AUDIO_RECORDER_RESERVATION_OFFSET;

    audio_recorder_make_header(reservation, AUDIO_RECORDER_RESERVATION_MAGIC, sequence,
                               AUDIO_RECORDER_PCM_BYTES, 0);
    /* Keep the legacy primary header erased until length and CRC are known.
     * The reservation lives in unused header space and makes reset recovery safe. */
    store->slot_kind[slot] = AUDIO_RECORDER_UNKNOWN;
    ret = store->io.write(store->io.context, offset, reservation, sizeof(reservation));
    if (ret == 0)
    {
        ret = store->io.read(store->io.context, offset, check, sizeof(check));
    }
    if (ret == 0 && memcmp(reservation, check, sizeof(check)) != 0)
    {
        ret = -EBADMSG;
    }
    if (ret != 0)
    {
        return ret;
    }
    store->slot_kind[slot] = AUDIO_RECORDER_PARTIAL;
    store->stream_slot = (int)slot;
    store->stream_id = sequence;
    store->stream_length = 0;
    store->stream_crc = 0;
    store->stream_error = 0;
    store->stream_erased_until = reclaimed ? AUDIO_RECORDER_DATA_OFFSET : AUDIO_RECORDER_SLOT_BYTES;
    return 0;
}
int audio_recorder_store_begin(struct audio_recorder_store *store)
{
    return audio_recorder_store_begin_impl(store, false);
}
int audio_recorder_store_begin_stream(struct audio_recorder_store *store)
{
    return audio_recorder_store_begin_impl(store, true);
}

int audio_recorder_store_append(struct audio_recorder_store *store, const void *pcm, size_t size)
{
    if (store == NULL || store->stream_slot < 0 || pcm == NULL || size == 0U || size % 2U != 0U ||
        size > AUDIO_RECORDER_PCM_BYTES - store->stream_length)
    {
        return -EINVAL;
    }
    if (store->stream_error != 0)
    {
        return store->stream_error;
    }
    const uint8_t *data = pcm;
    uint8_t check[512];
    uint32_t base = (uint32_t)store->stream_slot * AUDIO_RECORDER_SLOT_BYTES + AUDIO_RECORDER_DATA_OFFSET;

    for (size_t offset = 0; offset < size;)
    {
        size_t count = size - offset;

        if (count > sizeof(check))
        {
            count = sizeof(check);
        }
        uint32_t end = AUDIO_RECORDER_DATA_OFFSET + store->stream_length + count;
        while (end > store->stream_erased_until) {
            uint32_t sector = store->stream_erased_until;
            int erased = store->io.erase(store->io.context,
                (uint32_t)store->stream_slot * AUDIO_RECORDER_SLOT_BYTES + sector, 4096U);
            if (erased) { store->stream_error = erased; return erased; }
            store->stream_erased_until += 4096U;
            audio_recorder_store_yield(store);
        }
        int ret = store->io.write(store->io.context, base + store->stream_length, data + offset, count);
        if (ret == 0)
        {
            ret = store->io.read(store->io.context, base + store->stream_length, check, count);
        }
        if (ret == 0 && memcmp(check, data + offset, count) != 0)
        {
            ret = -EBADMSG;
        }
        if (ret != 0)
        {
            store->stream_error = ret;
            return ret;
        }
        store->stream_crc = audio_recorder_crc32(store->stream_crc, check, count);
        store->stream_length += (uint32_t)count;
        offset += count;
        audio_recorder_store_yield(store);
    }
    return 0;
}

int audio_recorder_store_finish(struct audio_recorder_store *store, uint32_t *id)
{
    if (store == NULL || id == NULL || store->stream_slot < 0 || store->stream_length == 0U)
    {
        return -EINVAL;
    }
    *id = 0;
    if (store->stream_error != 0)
    {
        return store->stream_error;
    }
    uint8_t header[AUDIO_RECORDER_HEADER];
    uint8_t check[AUDIO_RECORDER_HEADER];
    uint32_t sequence = store->stream_id;
    uint32_t base = (uint32_t)store->stream_slot * AUDIO_RECORDER_SLOT_BYTES;

    audio_recorder_make_header(header, AUDIO_RECORDER_MAGIC, sequence,
                               store->stream_length, store->stream_crc);
    store->pending_id = sequence;
    store->pending_length = store->stream_length;
    store->pending_crc = store->stream_crc;
    store->pending_slot = store->stream_slot;
    int ret = store->io.write(store->io.context, base, header, 28);

    if (ret == 0)
    {
        audio_recorder_put32(header + 28, AUDIO_RECORDER_COMMIT);
        ret = store->io.write(store->io.context, base + 28U, header + 28, 4);
    }
    if (ret == 0)
    {
        ret = store->io.read(store->io.context, base, check, sizeof(check));
    }
    if (ret == 0 && memcmp(header, check, sizeof(header)) != 0)
    {
        ret = -EBADMSG;
    }
    if (ret == 0)
    {
        ret = audio_recorder_store_scan(store);
    }
    if (ret == 0)
    {
        *id = sequence;
        store->pending_slot = -1;
        store->stream_slot = -1;
    }
    return ret;
}

void audio_recorder_store_abort(struct audio_recorder_store *store)
{
    if (store != NULL)
    {
        store->stream_slot = -1;
    }
}

int audio_recorder_store_delete(struct audio_recorder_store *store, uint32_t id)
{
    if (store == NULL || id == 0U)
    {
        return -EINVAL;
    }
    for (unsigned int i = 0; i < store->count; ++i)
    {
        if (store->entries[i].clip.id != id)
        {
            continue;
        }
        uint8_t slot = store->entries[i].slot;
        uint32_t base = (uint32_t)slot * AUDIO_RECORDER_SLOT_BYTES;
        uint8_t header[AUDIO_RECORDER_HEADER];
        int ret = store->io.read(store->io.context, base, header, sizeof(header));

        if (ret != 0)
        {
            return ret;
        }
        if (!audio_recorder_header_valid(header) || audio_recorder_get32(header + 8) != id ||
            audio_recorder_get32(header + 28) == UINT32_MAX)
        {
            return -EBADMSG;
        }
        if (audio_recorder_get32(header + 28) != AUDIO_RECORDER_COMMIT)
        {
            /* Retry after the marker changed but the previous scan failed. */
            return audio_recorder_store_scan(store);
        }
        /* NOR allows clearing bits without erasing. CRC excludes the commit
         * word: the intact header identifies a reclaimable deleted slot even
         * after restart. A partially cleared marker also ceases to be valid. */
        const uint8_t deleted[4] = {0};
        int write_ret = store->io.write(store->io.context, base + 28U, deleted, sizeof(deleted));

        ret = audio_recorder_store_scan(store);
        if (ret != 0)
        {
            return ret;
        }
        if (store->slot_kind[slot] == AUDIO_RECORDER_PARTIAL)
        {
            /* Includes a transport error returned after programming succeeded. */
            return 0;
        }
        return write_ret != 0 ? write_ret : -EIO;
    }
    return -ENOENT;
}

int audio_recorder_store_load(struct audio_recorder_store *store, uint32_t id,
                              void *pcm, size_t capacity, size_t *size)
{
    if (store == NULL || pcm == NULL || size == NULL)
    {
        return -EINVAL;
    }
    *size = 0;
    const struct audio_recorder_entry *entry = NULL;

    for (unsigned int i = 0; i < store->count; ++i)
    {
        if (store->entries[i].clip.id == id)
        {
            entry = &store->entries[i];
            break;
        }
    }
    if (entry == NULL)
    {
        return -ENOENT;
    }
    if (entry->length > capacity)
    {
        return -ENOBUFS;
    }
    uint8_t header[AUDIO_RECORDER_HEADER];
    int ret = store->io.read(store->io.context, entry->slot * AUDIO_RECORDER_SLOT_BYTES,
                              header, sizeof(header));

    if (ret != 0)
    {
        return ret;
    }
    if (!audio_recorder_header_valid(header) || audio_recorder_get32(header + 8) != id ||
        audio_recorder_get32(header + 28) != AUDIO_RECORDER_COMMIT)
    {
        /* A delete can persist even if its directory rescan reports an error. */
        return -ENOENT;
    }
    uint32_t crc = 0;

    for (uint32_t offset = 0; offset < entry->length;)
    {
        size_t count = entry->length - offset;

        if (count > 1024U)
        {
            count = 1024U;
        }
        int ret = store->io.read(store->io.context,
                                 entry->slot * AUDIO_RECORDER_SLOT_BYTES + AUDIO_RECORDER_DATA_OFFSET + offset,
                                 (uint8_t *)pcm + offset, count);
        if (ret != 0)
        {
            return ret;
        }
        crc = audio_recorder_crc32(crc, (uint8_t *)pcm + offset, count);
        offset += count;
        audio_recorder_store_yield(store);
    }
    if (crc != entry->crc)
    {
        return -EBADMSG;
    }
    *size = entry->length;
    return 0;
}

int audio_recorder_store_resume(struct audio_recorder_store *store)
{
    if (!store || store->stream_slot < 0) return -EINVAL;
    store->stream_error = 0;
    return 0;
}
int audio_recorder_reader_open(struct audio_recorder_store *store, uint32_t id,
                               struct audio_recorder_reader *reader)
{
    if (!store || !reader) return -EINVAL;
    for (unsigned i = 0; i < store->count; ++i) {
        const struct audio_recorder_entry *entry = &store->entries[i];
        if (entry->clip.id != id) continue;
        uint8_t h[AUDIO_RECORDER_HEADER];
        int ret = store->io.read(store->io.context, entry->slot * AUDIO_RECORDER_SLOT_BYTES,
                                 h, sizeof(h));
        if (ret) return ret;
        if (!audio_recorder_header_valid(h) || audio_recorder_get32(h+8) != id ||
            audio_recorder_get32(h+28) != AUDIO_RECORDER_COMMIT ||
            audio_recorder_get32(h+16) != entry->length ||
            audio_recorder_get32(h+20) != entry->crc) return -EBADMSG;
        reader->store = store;
        reader->entry = *entry;
        return 0;
    }
    return -ENOENT;
}
int audio_recorder_reader_read(struct audio_recorder_reader *reader, uint32_t offset,
                               void *data, size_t size)
{
    if (!reader || !reader->store || !data || !size || offset > reader->entry.length ||
        size > reader->entry.length - offset) return -EINVAL;
    return reader->store->io.read(reader->store->io.context,
        reader->entry.slot * AUDIO_RECORDER_SLOT_BYTES + AUDIO_RECORDER_DATA_OFFSET + offset,
        data, size);
}

bool audio_recorder_store_is_committed_header(const void *data, size_t size)
{
    return data && size >= AUDIO_RECORDER_HEADER && audio_recorder_header_valid(data) &&
        audio_recorder_get32((const uint8_t *)data + 28) == AUDIO_RECORDER_COMMIT;
}
