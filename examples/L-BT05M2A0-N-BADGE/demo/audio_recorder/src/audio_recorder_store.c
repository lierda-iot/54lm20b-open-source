#include "audio_recorder_store.h"

#include <errno.h>
#include <string.h>

#define AUDIO_RECORDER_MAGIC 0x31524341U /* ACR1 */
#define AUDIO_RECORDER_COMMIT 0x51a7c0deU
#define AUDIO_RECORDER_HEADER 32U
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

static bool audio_recorder_header_valid(const uint8_t *h)
{
    uint32_t length = audio_recorder_get32(h + 16);

    return audio_recorder_get32(h) == AUDIO_RECORDER_MAGIC && audio_recorder_get32(h + 4) == 1U &&
           audio_recorder_get32(h + 8) != 0U && audio_recorder_get32(h + 8) != UINT32_MAX &&
           audio_recorder_get32(h + 12) == AUDIO_RECORDER_RATE && length > 0U &&
           length <= AUDIO_RECORDER_RAM_BYTES && length % 2U == 0U &&
           audio_recorder_get32(h + 24) == audio_recorder_crc32(0, h, 24);
}

static int audio_recorder_store_scan(struct audio_recorder_store *store)
{
    uint8_t header[AUDIO_RECORDER_HEADER];
    struct audio_recorder_entry entries[AUDIO_RECORDER_MAX_CLIPS] = {0};
    uint8_t kinds[AUDIO_RECORDER_MAX_CLIPS];
    uint8_t count = 0;
    uint32_t max_id = 0;

    for (unsigned int slot = 0; slot < AUDIO_RECORDER_MAX_CLIPS; ++slot)
    {
        int ret = store->io.read(store->io.context, slot * AUDIO_RECORDER_SLOT_BYTES,
                                  header, sizeof(header));
        if (ret != 0)
        {
            return ret;
        }
        if (audio_recorder_erased(header, sizeof(header)))
        {
            kinds[slot] = AUDIO_RECORDER_EMPTY;
        }
        else if (audio_recorder_header_valid(header))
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
            kinds[slot] = AUDIO_RECORDER_UNKNOWN;
        }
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

static int audio_recorder_store_prepare(struct audio_recorder_store *store, unsigned int slot)
{
    uint32_t base = slot * AUDIO_RECORDER_SLOT_BYTES;

    if (store->slot_kind[slot] == AUDIO_RECORDER_PARTIAL)
    {
        /* Reclaim only an incomplete recording recognized by its valid header. */
        /* Header last: preserve the recognized reclaim marker if power drops
         * while erasing the PCM area. */
        for (uint32_t sector = 1; sector <= AUDIO_RECORDER_SLOT_BYTES / 4096U; ++sector)
        {
            uint32_t offset = (sector % (AUDIO_RECORDER_SLOT_BYTES / 4096U)) * 4096U;
            int ret = store->io.erase(store->io.context, base + offset, 4096);

            if (ret != 0)
            {
                return ret;
            }
            audio_recorder_store_yield(store);
        }
    }
    else
    {
        uint8_t check[512];

        /* An erased header does not prove the rest of a slot is unused. */
        for (uint32_t offset = 0; offset < AUDIO_RECORDER_SLOT_BYTES; offset += sizeof(check))
        {
            int ret = store->io.read(store->io.context, base + offset, check, sizeof(check));

            if (ret != 0)
            {
                return ret;
            }
            if (!audio_recorder_erased(check, sizeof(check)))
            {
                store->slot_kind[slot] = AUDIO_RECORDER_UNKNOWN;
                return -EEXIST;
            }
            audio_recorder_store_yield(store);
        }
    }
    return 0;
}

int audio_recorder_store_save(struct audio_recorder_store *store, const void *pcm,
                              size_t size, uint32_t *id)
{
    uint8_t header[AUDIO_RECORDER_HEADER];
    uint8_t check[512];
    const uint8_t *data = pcm;
    int ret;

    if (store == NULL || pcm == NULL || id == NULL || size == 0U ||
        size > AUDIO_RECORDER_RAM_BYTES || size % 2U != 0U)
    {
        return -EINVAL;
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
    unsigned int slot;

    for (slot = 0; slot < AUDIO_RECORDER_MAX_CLIPS; ++slot)
    {
        if (store->slot_kind[slot] != AUDIO_RECORDER_EMPTY &&
            store->slot_kind[slot] != AUDIO_RECORDER_PARTIAL)
        {
            continue;
        }
        ret = audio_recorder_store_prepare(store, slot);
        if (ret == -EEXIST)
        {
            continue;
        }
        if (ret != 0)
        {
            return ret;
        }
        break;
    }
    if (slot == AUDIO_RECORDER_MAX_CLIPS)
    {
        return -ENOSPC;
    }
    uint32_t sequence = store->max_id + 1U;

    if (sequence == UINT32_MAX || sequence == 0U)
    {
        return -EOVERFLOW;
    }
    uint32_t base = slot * AUDIO_RECORDER_SLOT_BYTES;

    memset(header, 0xff, sizeof(header));
    audio_recorder_put32(header, AUDIO_RECORDER_MAGIC);
    audio_recorder_put32(header + 4, 1);
    audio_recorder_put32(header + 8, sequence);
    audio_recorder_put32(header + 12, AUDIO_RECORDER_RATE);
    audio_recorder_put32(header + 16, (uint32_t)size);
    audio_recorder_put32(header + 20, crc);
    audio_recorder_put32(header + 24, audio_recorder_crc32(0, header, 24));
    store->pending_id = sequence;
    store->pending_length = (uint32_t)size;
    store->pending_crc = crc;
    store->pending_slot = (int)slot;
    store->slot_kind[slot] = AUDIO_RECORDER_PARTIAL;
    ret = store->io.write(store->io.context, base, header, 28);
    if (ret != 0)
    {
        return ret;
    }
    uint32_t verified_crc = 0;

    for (size_t offset = 0; offset < size;)
    {
        size_t count = size - offset;

        if (count > sizeof(check))
        {
            count = sizeof(check);
        }
        ret = store->io.write(store->io.context, base + AUDIO_RECORDER_DATA_OFFSET + offset,
                              data + offset, count);
        if (ret == 0)
        {
            ret = store->io.read(store->io.context, base + AUDIO_RECORDER_DATA_OFFSET + offset,
                                 check, count);
        }
        if (ret != 0)
        {
            return ret;
        }
        if (memcmp(check, data + offset, count) != 0)
        {
            return -EBADMSG;
        }
        verified_crc = audio_recorder_crc32(verified_crc, check, count);
        offset += count;
        audio_recorder_store_yield(store);
    }
    if (verified_crc != crc)
    {
        return -EBADMSG;
    }
    audio_recorder_put32(header + 28, AUDIO_RECORDER_COMMIT);
    ret = store->io.write(store->io.context, base + 28U, header + 28, 4);
    if (ret == 0)
    {
        ret = store->io.read(store->io.context, base, check, sizeof(header));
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
    }
    return ret;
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
