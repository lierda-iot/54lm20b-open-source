#include "audio_recorder_store.h"
#include <errno.h>
#include <string.h>

#define BLOCK_MAGIC 0x33425241U /* ARB3 */
#define FILE_MAGIC 0x33524341U  /* ACR3 */
#define PCM_MAGIC 0x31524341U
#define OPUS_MAGIC 0x32524341U
#define COMMIT 0x51a7c0deU
#define LEGACY_BLOCKS (AUDIO_RECORDER_SLOT_BYTES / AUDIO_RECORDER_BLOCK_BYTES)
#define LEGACY_SLOTS (AUDIO_RECORDER_STORE_BYTES / AUDIO_RECORDER_SLOT_BYTES)
enum { UNKNOWN, EMPTY, RECLAIM, OLD_RECLAIM, LIVE, ACTIVE, OWNED };

static uint32_t get32(const uint8_t *p)
{
    return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void put32(uint8_t *p, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8U * i));
}
uint32_t audio_recorder_crc32(uint32_t previous, const void *data, size_t size)
{
    uint32_t crc = ~previous;
    const uint8_t *p = data;
    for (size_t i = 0; i < size; ++i) {
        crc ^= p[i];
        for (unsigned bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320U & (0U - (crc & 1U)));
    }
    return ~crc;
}
static void yield(struct audio_recorder_store *s)
{
    if (s->io.yield) s->io.yield(s->io.context);
}
static bool erased(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; ++i) if (p[i] != 0xff) return false;
    return true;
}
static bool valid_id(uint32_t id) { return id && id != UINT32_MAX; }
static uint32_t base(unsigned block) { return block * AUDIO_RECORDER_BLOCK_BYTES; }
static bool block_valid(const uint8_t *h)
{
    return get32(h) == BLOCK_MAGIC && valid_id(get32(h + 4)) &&
        get32(h + 8) < AUDIO_RECORDER_BLOCK_COUNT && get32(h + 12) == audio_recorder_crc32(0, h, 12);
}
static uint16_t next_block(const uint8_t *h)
{
    uint32_t n = get32(h + 16);
    return n < AUDIO_RECORDER_BLOCK_COUNT && get32(h + 20) == ~n ? (uint16_t)n : AUDIO_RECORDER_NO_BLOCK;
}
static bool legacy_valid(const uint8_t *h, uint32_t magic)
{
    uint32_t length = get32(h + 16), pcm = magic == OPUS_MAGIC ? get32(h + 12) : length;
    return get32(h) == magic && get32(h + 4) == (magic == OPUS_MAGIC ? 2U : 1U) &&
        valid_id(get32(h + 8)) && (magic == OPUS_MAGIC || get32(h + 12) == AUDIO_RECORDER_RATE) &&
        pcm && pcm <= AUDIO_RECORDER_PCM_BYTES && !(pcm % 2U) && length &&
        length <= AUDIO_RECORDER_SLOT_BYTES - AUDIO_RECORDER_DATA_OFFSET &&
        get32(h + 24) == audio_recorder_crc32(0, h, 24);
}
bool audio_recorder_store_is_committed_header(const void *data, size_t size)
{
    const uint8_t *h = data;
    return h && size >= 32 && (legacy_valid(h, PCM_MAGIC) || legacy_valid(h, OPUS_MAGIC)) &&
        get32(h + 28) == COMMIT;
}
bool audio_recorder_store_is_recording_header(const void *data, size_t size)
{
    return audio_recorder_store_is_committed_header(data, size) ||
        (data && size >= AUDIO_RECORDER_BLOCK_HEADER && block_valid(data));
}
static bool file_valid(const uint8_t *h, uint32_t id)
{
    uint32_t pcm = get32(h + 8), length = get32(h + 12);
    return get32(h) == FILE_MAGIC && get32(h + 4) == id && pcm &&
        pcm <= AUDIO_RECORDER_PCM_BYTES && !(pcm % 2U) && length && length <= AUDIO_RECORDER_STORE_BYTES &&
        get32(h + 20) <= AUDIO_RECORDER_FORMAT_OPUS &&
        get32(h + 24) == audio_recorder_crc32(0, h, 24) && get32(h + 28) == COMMIT;
}
static int insert_entry(struct audio_recorder_entry *entries, uint16_t *count,
                         const struct audio_recorder_entry *entry)
{
    for (unsigned i = 0; i < *count; ++i) if (entries[i].clip.id == entry->clip.id) return -EEXIST;
    if (*count >= AUDIO_RECORDER_INDEX_CAPACITY) return -EOVERFLOW;
    unsigned pos = *count;
    while (pos && entries[pos - 1].clip.id < entry->clip.id) {
        entries[pos] = entries[pos - 1]; --pos;
    }
    entries[pos] = *entry; ++*count;
    return 0;
}
/* Verify an erased sector, not just its header: foreign payload is never erased. */
static int verify_erased(struct audio_recorder_store *s, unsigned block)
{
    uint8_t check[512];
    for (unsigned off = 0; off < AUDIO_RECORDER_BLOCK_BYTES; off += sizeof(check)) {
        int ret = s->io.read(s->io.context, base(block) + off, check, sizeof(check));
        if (ret) return ret;
        if (!erased(check, sizeof(check))) return -ENOTEMPTY;
        yield(s);
    }
    return 0;
}
static int scan(struct audio_recorder_store *s)
{
    uint8_t legacy[LEGACY_SLOTS]; /* 0=unrecognized, 1=live, 2=owned/deleted */
    uint16_t legacy_used[LEGACY_SLOTS] = {0};
    uint8_t h[64];
    uint16_t count = 0;
    uint32_t max_id = s->max_id;
    memset(legacy, 0, sizeof(legacy));
    memset(s->scan_kind, UNKNOWN, sizeof(s->scan_kind));
    memset(s->scan_ids, 0, sizeof(s->scan_ids));
    memset(s->scan_seq, 0xff, sizeof(s->scan_seq));
    memset(s->scan_next, 0xff, sizeof(s->scan_next));
    for (unsigned slot = 0; slot < LEGACY_SLOTS; ++slot) {
        int ret = s->io.read(s->io.context, slot * AUDIO_RECORDER_SLOT_BYTES, h, sizeof(h));
        if (ret) return ret;
        bool pcm = legacy_valid(h, PCM_MAGIC), opus = legacy_valid(h, OPUS_MAGIC);
        if (pcm || opus) {
            uint32_t id = get32(h + 8);
            if (id > max_id) max_id = id;
            legacy[slot] = get32(h + 28) == COMMIT ? 1 : 2;
            if (legacy[slot] == 1) {
                legacy_used[slot] = (uint16_t)(1U + (get32(h + 16) + AUDIO_RECORDER_BLOCK_BYTES - 1U) / AUDIO_RECORDER_BLOCK_BYTES);
                struct audio_recorder_entry e = {
                    .clip = {.id = id}, .length = get32(h + 16), .crc = get32(h + 20),
                    .pcm_bytes = get32(h + (opus ? 12 : 16)), .slot = slot * LEGACY_BLOCKS,
                    .format = opus ? AUDIO_RECORDER_FORMAT_OPUS : AUDIO_RECORDER_FORMAT_PCM, .legacy = true,
                };
                e.clip.duration_ms = e.pcm_bytes * 1000U / AUDIO_RECORDER_BYTES_PER_SECOND;
                ret = insert_entry(s->scan_entries, &count, &e);
                if (ret) return ret;
            }
        } else if ((legacy_valid(h + 32, 0x53524341U) || legacy_valid(h + 32, 0x4f524341U)) &&
                    get32(h + 60) == UINT32_MAX) {
            legacy[slot] = 2;
            if (get32(h + 40) > max_id) max_id = get32(h + 40);
        }
    }
    for (unsigned b = 0; b < AUDIO_RECORDER_BLOCK_COUNT; ++b) {
        unsigned old = b / LEGACY_BLOCKS;
        if (legacy[old] == 1 && b % LEGACY_BLOCKS < legacy_used[old]) {
            s->scan_kind[b] = LIVE; continue;
        }
        int ret = s->io.read(s->io.context, base(b), h, sizeof(h));
        if (ret) return ret;
        s->scan_next[b] = next_block(h);
        if (block_valid(h)) {
            s->scan_kind[b] = OWNED;
            s->scan_ids[b] = get32(h + 4);
            s->scan_seq[b] = (uint16_t)get32(h + 8);
            s->scan_next[b] = next_block(h);
            if (s->scan_ids[b] > max_id) max_id = s->scan_ids[b];
        } else if (get32(h) == BLOCK_MAGIC) {
            /* A damaged new header might belong to a committed clip. */
            s->scan_kind[b] = UNKNOWN;
        } else if (legacy[old] != 0 && !erased(h, sizeof(h))) {
            s->scan_kind[b] = OLD_RECLAIM;
        } else if (erased(h, sizeof(h))) {
            ret = verify_erased(s, b);
            if (ret && ret != -ENOTEMPTY) return ret;
            s->scan_kind[b] = ret == 0 ? EMPTY : legacy[old] != 0 ? OLD_RECLAIM : UNKNOWN;
        } else if (legacy[old] != 0) s->scan_kind[b] = OLD_RECLAIM;
        yield(s);
    }
    for (unsigned b = 0; b < AUDIO_RECORDER_BLOCK_COUNT; ++b) {
        if (s->scan_seq[b] != 0) continue;
        int ret = s->io.read(s->io.context, base(b), h, sizeof(h));
        if (ret) return ret;
        uint32_t id = s->scan_ids[b];
        if (get32(h + 24) == 0) continue; /* Explicitly deleted. */
        if (file_valid(h + 32, id)) {
            struct audio_recorder_entry e = {
                .clip = {.id = id}, .pcm_bytes = get32(h + 40), .length = get32(h + 44),
                .crc = get32(h + 48), .format = (uint8_t)get32(h + 52), .slot = b,
            };
            e.clip.duration_ms = e.pcm_bytes * 1000U / AUDIO_RECORDER_BYTES_PER_SECOND;
            /* Validate a finite, ordered chain. Even a damaged committed file
             * remains protected and listed; playback reports its corruption. */
            for (unsigned j = 0; j < AUDIO_RECORDER_BLOCK_COUNT; ++j)
                if (s->scan_ids[j] == id) s->scan_kind[j] = LIVE;
            unsigned chain = b;
            for (unsigned step = 0; step < AUDIO_RECORDER_BLOCK_COUNT; ++step) {
                s->scan_kind[chain] = LIVE;
                uint16_t next = s->scan_next[chain];
                if (next == AUDIO_RECORDER_NO_BLOCK) break;
                chain = next;
            }
            ret = insert_entry(s->scan_entries, &count, &e);
            if (ret) return ret;
        } else if (get32(h + 24) != UINT32_MAX || get32(h + 60) != UINT32_MAX) {
            for (unsigned j = 0; j < AUDIO_RECORDER_BLOCK_COUNT; ++j)
                if (s->scan_ids[j] == id) s->scan_kind[j] = LIVE;
        }
    }
    for (unsigned b = 0; b < AUDIO_RECORDER_BLOCK_COUNT; ++b)
        if (s->scan_kind[b] == OWNED) s->scan_kind[b] = RECLAIM;
    memcpy(s->entries, s->scan_entries, count * sizeof(s->entries[0]));
    memcpy(s->block_kind, s->scan_kind, sizeof(s->block_kind));
    s->count = count; s->max_id = max_id;
    if (s->prepared_slot >= 0 && s->block_kind[s->prepared_slot] != EMPTY) s->prepared_slot = -1;
    return 0;
}
int audio_recorder_store_init(struct audio_recorder_store *s, const struct audio_recorder_store_io *io)
{
    if (!s || !io || !io->read || !io->write || !io->erase) return -EINVAL;
    memset(s, 0, sizeof(*s)); s->io = *io;
    s->pending_slot = s->prepared_slot = s->stream_slot = s->pending_next = -1;
    /* Diagnose the old whole-chip music layout without erasing/migrating it.
     * Header recognition does not claim the old MP3's payload CRC is valid. */
    uint8_t h[64];
    int ret = io->read(io->context, 0, h, sizeof(h));
    if (ret) return ret;
    if (get32(h) == 0x3153554dU && get32(h + 4) == 1 && get32(h + 8) == 64 &&
        get32(h + 12) == AUDIO_RECORDER_RATE && get32(h + 16) == 1 && get32(h + 20) == 16 &&
        get32(h + 24) && get32(h + 24) <= 0x400000U - 4096U &&
        get32(h + 56) == audio_recorder_crc32(0, h, 56) && get32(h + 60) == 0x444f4f47U)
        s->legacy_music_bytes = get32(h + 24);
    return scan(s);
}
static bool free_kind(uint8_t kind) { return kind == EMPTY || kind == RECLAIM || kind == OLD_RECLAIM; }
uint32_t audio_recorder_store_payload_capacity(const struct audio_recorder_store *s)
{
    uint32_t n = 0;
    for (unsigned b = 0; b < AUDIO_RECORDER_BLOCK_COUNT; ++b) n += free_kind(s->block_kind[b]);
    return n ? n * (AUDIO_RECORDER_BLOCK_BYTES - AUDIO_RECORDER_BLOCK_HEADER) - 32U : 0;
}
uint32_t audio_recorder_store_free_bytes(const struct audio_recorder_store *s)
{
    uint32_t n = 0;
    for (unsigned b = 0; b < AUDIO_RECORDER_BLOCK_COUNT; ++b) n += free_kind(s->block_kind[b]);
    uint32_t bytes = n * (AUDIO_RECORDER_BLOCK_BYTES - AUDIO_RECORDER_BLOCK_HEADER);
    if (s->stream_slot >= 0) bytes += AUDIO_RECORDER_BLOCK_BYTES - s->stream_cursor;
    else if (bytes) bytes -= 32U;
    return bytes;
}
bool audio_recorder_store_nearly_full(uint32_t bytes)
{
    return (uint64_t)bytes * 100U <= (uint64_t)AUDIO_RECORDER_STORE_BYTES * 2U;
}
void audio_recorder_store_stats(const struct audio_recorder_store *s, struct audio_recorder_store_stats *out)
{
    memset(out, 0, sizeof(*out));
    out->free_bytes = audio_recorder_store_free_bytes(s);
    out->legacy_music_bytes = s->legacy_music_bytes;
    for (unsigned b = 0; b < AUDIO_RECORDER_BLOCK_COUNT; ++b) {
        uint8_t kind = s->block_kind[b];
        out->free_blocks += free_kind(kind);
        out->reclaimable_blocks += kind == RECLAIM || kind == OLD_RECLAIM;
        out->live_blocks += kind == LIVE;
        out->unknown_blocks += kind == UNKNOWN;
        out->active_blocks += kind == ACTIVE;
    }
    for (unsigned i = 0; i < s->count; ++i) {
        out->payload_bytes += s->entries[i].length;
        out->pcm_bytes += s->entries[i].pcm_bytes;
        out->pcm_clips += s->entries[i].format == AUDIO_RECORDER_FORMAT_PCM;
        out->opus_clips += s->entries[i].format == AUDIO_RECORDER_FORMAT_OPUS;
    }
}
int audio_recorder_store_reclaim_unknown(struct audio_recorder_store *s)
{
    if (!s) return -EINVAL;
    if (s->stream_slot >= 0 || s->pending_slot >= 0) return -EBUSY;
    for (unsigned b = 0; b < AUDIO_RECORDER_BLOCK_COUNT; ++b) {
        if (s->block_kind[b] != UNKNOWN) continue;
        int ret = s->io.erase(s->io.context, base(b), AUDIO_RECORDER_BLOCK_BYTES);
        if (ret) return ret;
        ret = verify_erased(s, b);
        if (ret) return ret;
        s->block_kind[b] = EMPTY;
        if (b == 0) s->legacy_music_bytes = 0;
        yield(s);
    }
    return 0;
}
static int candidate(struct audio_recorder_store *s)
{
    for (unsigned kind = EMPTY; kind <= OLD_RECLAIM; ++kind) {
        for (unsigned b = 0; b < AUDIO_RECORDER_BLOCK_COUNT; ++b) {
            if (s->block_kind[b] != kind) continue;
            if (kind == OLD_RECLAIM && b % LEGACY_BLOCKS == 0) {
                bool tails = false;
                for (unsigned j = b + 1; j < b + LEGACY_BLOCKS; ++j)
                    tails |= s->block_kind[j] == OLD_RECLAIM;
                if (tails) continue; /* Legacy ownership proof is erased last. */
            }
            return (int)b;
        }
    }
    return -ENOSPC;
}
int audio_recorder_store_prepare_next(struct audio_recorder_store *s)
{
    if (!s) return -EINVAL;
    if (s->prepared_slot >= 0) return 0;
    int b = candidate(s);
    if (b < 0) return b;
    if (s->block_kind[b] != EMPTY) {
        int ret = s->io.erase(s->io.context, base((unsigned)b), AUDIO_RECORDER_BLOCK_BYTES);
        if (ret) return ret;
        ret = verify_erased(s, (unsigned)b);
        if (ret) return ret;
        s->block_kind[b] = EMPTY;
    }
    s->prepared_slot = b;
    return 0;
}
static int write_checked(struct audio_recorder_store *s, uint32_t offset, const void *data, size_t size)
{
    uint8_t check[512];
    if (size > sizeof(check)) return -EINVAL;
    int ret = s->io.write(s->io.context, offset, data, size);
    if (!ret) ret = s->io.read(s->io.context, offset, check, size);
    if (!ret && memcmp(check, data, size)) ret = -EBADMSG;
    return ret;
}
static int write_block(struct audio_recorder_store *s, unsigned b, unsigned seq)
{
    uint8_t h[16];
    put32(h, BLOCK_MAGIC); put32(h + 4, s->stream_id); put32(h + 8, seq);
    put32(h + 12, audio_recorder_crc32(0, h, 12));
    return write_checked(s, base(b), h, sizeof(h));
}
static int begin(struct audio_recorder_store *s, enum audio_recorder_format format)
{
    if (!s) return -EINVAL;
    if (s->stream_slot >= 0 || s->pending_slot >= 0) return -EBUSY;
    if (s->max_id >= UINT32_MAX - 1U) return -EOVERFLOW;
    int ret = audio_recorder_store_prepare_next(s);
    if (ret) return ret;
    unsigned b = (unsigned)s->prepared_slot;
    s->prepared_slot = -1; s->stream_slot = (int)b;
    s->stream_id = ++s->max_id; s->stream_length = s->stream_crc = s->stream_pcm_bytes = 0;
    s->stream_cursor = AUDIO_RECORDER_HEAD_HEADER; s->stream_format = format;
    s->stream_block_count = 1; s->stream_blocks[0] = b; s->pending_next = -1;
    s->block_kind[b] = ACTIVE;
    ret = write_block(s, b, 0);
    s->stream_error = ret;
    return ret;
}
int audio_recorder_store_begin(struct audio_recorder_store *s) { return begin(s, AUDIO_RECORDER_FORMAT_PCM); }
int audio_recorder_store_begin_stream(struct audio_recorder_store *s) { return begin(s, AUDIO_RECORDER_FORMAT_PCM); }
int audio_recorder_store_begin_opus(struct audio_recorder_store *s) { return begin(s, AUDIO_RECORDER_FORMAT_OPUS); }
int audio_recorder_store_resume(struct audio_recorder_store *s)
{
    if (!s || s->stream_slot < 0) return -EINVAL;
    /* Rewriting the immutable head prefix also resolves a torn initial write. */
    int ret = write_block(s, (unsigned)s->stream_slot, 0);
    s->stream_error = ret;
    return ret;
}
static int advance(struct audio_recorder_store *s)
{
    if (s->pending_next < 0) {
        int ret = audio_recorder_store_prepare_next(s);
        if (ret) return ret;
        s->pending_next = s->prepared_slot; s->prepared_slot = -1;
        s->block_kind[s->pending_next] = ACTIVE;
        s->stream_blocks[s->stream_block_count++] = (uint16_t)s->pending_next;
    }
    unsigned ordinal = s->stream_block_count - 1U;
    int ret = write_block(s, (unsigned)s->pending_next, ordinal);
    if (ret) return ret;
    uint8_t link[8];
    put32(link, (uint32_t)s->pending_next); put32(link + 4, ~(uint32_t)s->pending_next);
    ret = write_checked(s, base(s->stream_blocks[ordinal - 1U]) + 16U, link, sizeof(link));
    if (ret) return ret;
    s->pending_next = -1; s->stream_cursor = AUDIO_RECORDER_BLOCK_HEADER;
    return 0;
}
int audio_recorder_store_append(struct audio_recorder_store *s, const void *data, size_t size)
{
    if (!s || s->stream_slot < 0 || !data || !size || s->pending_slot >= 0 ||
        s->stream_length > AUDIO_RECORDER_STORE_BYTES || size > AUDIO_RECORDER_STORE_BYTES - s->stream_length)
        return -EINVAL;
    if (s->stream_error) return s->stream_error;
    const uint8_t *p = data;
    for (size_t offset = 0; offset < size;) {
        if (s->stream_cursor == AUDIO_RECORDER_BLOCK_BYTES) {
            int ret = advance(s);
            if (ret) { s->stream_error = ret; return ret; }
        }
        size_t n = size - offset;
        if (n > 512U) n = 512U;
        if (n > AUDIO_RECORDER_BLOCK_BYTES - s->stream_cursor) n = AUDIO_RECORDER_BLOCK_BYTES - s->stream_cursor;
        unsigned b = s->stream_blocks[s->stream_block_count - 1U];
        int ret = write_checked(s, base(b) + s->stream_cursor, p + offset, n);
        if (ret) { s->stream_error = ret; return ret; }
        s->stream_crc = audio_recorder_crc32(s->stream_crc, p + offset, n);
        s->stream_length += (uint32_t)n; s->stream_cursor += (uint32_t)n; offset += n;
        yield(s);
    }
    return 0;
}
int audio_recorder_store_finish(struct audio_recorder_store *s, uint32_t *id)
{
    if (!s || !id || s->stream_slot < 0 || !s->stream_length) return -EINVAL;
    *id = 0;
    if (s->stream_error) return s->stream_error;
    uint32_t pcm = s->stream_format == AUDIO_RECORDER_FORMAT_PCM ? s->stream_length : s->stream_pcm_bytes;
    if (!pcm || pcm > AUDIO_RECORDER_PCM_BYTES || pcm % 2U) return -EINVAL;
    uint8_t h[32]; memset(h, 0xff, sizeof(h));
    put32(h, FILE_MAGIC); put32(h + 4, s->stream_id); put32(h + 8, pcm);
    put32(h + 12, s->stream_length); put32(h + 16, s->stream_crc); put32(h + 20, s->stream_format);
    put32(h + 24, audio_recorder_crc32(0, h, 24));
    uint32_t off = base((unsigned)s->stream_slot) + 32U;
    s->pending_slot = s->stream_slot;
    int ret = write_checked(s, off, h, 28);
    if (!ret) { put32(h + 28, COMMIT); ret = write_checked(s, off + 28, h + 28, 4); }
    if (ret) return ret;
    struct audio_recorder_entry e = {
        .clip = {.id = s->stream_id, .duration_ms = pcm * 1000U / AUDIO_RECORDER_BYTES_PER_SECOND},
        .length = s->stream_length, .pcm_bytes = pcm, .crc = s->stream_crc,
        .slot = (uint16_t)s->stream_slot, .format = s->stream_format,
    };
    ret = insert_entry(s->entries, &s->count, &e);
    if (ret) return ret;
    for (unsigned i = 0; i < s->stream_block_count; ++i) s->block_kind[s->stream_blocks[i]] = LIVE;
    *id = s->stream_id; s->stream_slot = s->pending_slot = -1;
    return 0;
}
int audio_recorder_store_finish_opus(struct audio_recorder_store *s, uint32_t pcm, uint32_t *id)
{
    if (!s || s->stream_format != AUDIO_RECORDER_FORMAT_OPUS) return -EINVAL;
    s->stream_pcm_bytes = pcm;
    return audio_recorder_store_finish(s, id);
}
void audio_recorder_store_abort(struct audio_recorder_store *s)
{
    if (!s || s->pending_slot >= 0) return; /* An ambiguous commit must be retried, not reclaimed. */
    for (unsigned i = 0; i < s->stream_block_count; ++i) s->block_kind[s->stream_blocks[i]] = RECLAIM;
    s->stream_slot = s->pending_next = -1; s->stream_block_count = 0;
}
int audio_recorder_store_save(struct audio_recorder_store *s, const void *pcm, size_t bytes, uint32_t *id)
{
    if (!pcm || !bytes || bytes > AUDIO_RECORDER_PCM_BYTES || bytes % 2U) return -EINVAL;
    int ret = audio_recorder_store_begin(s);
    if (!ret) ret = audio_recorder_store_append(s, pcm, bytes);
    if (!ret) ret = audio_recorder_store_finish(s, id);
    if (ret) audio_recorder_store_abort(s);
    return ret;
}
int audio_recorder_reader_open(struct audio_recorder_store *s, uint32_t id, struct audio_recorder_reader *r)
{
    if (!s || !r) return -EINVAL;
    for (unsigned i = 0; i < s->count; ++i) {
        const struct audio_recorder_entry *e = &s->entries[i];
        if (e->clip.id != id) continue;
        uint8_t h[64];
        int ret = s->io.read(s->io.context, base(e->slot), h, sizeof(h));
        if (ret) return ret;
        if (e->legacy) {
            if (!audio_recorder_store_is_committed_header(h, 32) || get32(h + 8) != id ||
                get32(h + 16) != e->length || get32(h + 20) != e->crc) return -EBADMSG;
        } else if (!block_valid(h) || get32(h + 4) != id || get32(h + 8) != 0 ||
                   get32(h + 24) == 0 || !file_valid(h + 32, id) ||
                   get32(h + 40) != e->pcm_bytes || get32(h + 44) != e->length || get32(h + 48) != e->crc)
            return -EBADMSG;
        *r = (struct audio_recorder_reader){.store = s, .entry = *e, .block = e->slot};
        return 0;
    }
    return -ENOENT;
}
int audio_recorder_reader_read(struct audio_recorder_reader *r, uint32_t offset, void *data, size_t bytes)
{
    if (!r || !r->store || !data || !bytes || offset > r->entry.length || bytes > r->entry.length - offset)
        return -EINVAL;
    struct audio_recorder_store *s = r->store;
    if (r->entry.legacy) return s->io.read(s->io.context, base(r->entry.slot) + AUDIO_RECORDER_DATA_OFFSET + offset, data, bytes);
    uint8_t *p = data;
    while (bytes) {
        unsigned ordinal = offset < AUDIO_RECORDER_BLOCK_BYTES - AUDIO_RECORDER_HEAD_HEADER ? 0 :
            1U + (offset - (AUDIO_RECORDER_BLOCK_BYTES - AUDIO_RECORDER_HEAD_HEADER)) /
                  (AUDIO_RECORDER_BLOCK_BYTES - AUDIO_RECORDER_BLOCK_HEADER);
        unsigned within = ordinal == 0 ? AUDIO_RECORDER_HEAD_HEADER + offset : AUDIO_RECORDER_BLOCK_HEADER +
            (offset - (AUDIO_RECORDER_BLOCK_BYTES - AUDIO_RECORDER_HEAD_HEADER)) %
                (AUDIO_RECORDER_BLOCK_BYTES - AUDIO_RECORDER_BLOCK_HEADER);
        if (ordinal >= AUDIO_RECORDER_BLOCK_COUNT) return -EBADMSG;
        if (ordinal < r->ordinal) { r->ordinal = 0; r->block = r->entry.slot; }
        while (r->ordinal < ordinal) {
            uint8_t h[32];
            int ret = s->io.read(s->io.context, base(r->block), h, sizeof(h));
            if (ret) return ret;
            if (!block_valid(h) || get32(h + 4) != r->entry.clip.id || get32(h + 8) != r->ordinal)
                return -EBADMSG;
            uint16_t next = next_block(h);
            if (next == AUDIO_RECORDER_NO_BLOCK) return -EBADMSG;
            ret = s->io.read(s->io.context, base(next), h, 16);
            if (ret) return ret;
            if (!block_valid(h) || get32(h + 4) != r->entry.clip.id || get32(h + 8) != r->ordinal + 1U)
                return -EBADMSG;
            r->block = next; ++r->ordinal;
        }
        size_t n = AUDIO_RECORDER_BLOCK_BYTES - within;
        if (n > bytes) n = bytes;
        int ret = s->io.read(s->io.context, base(r->block) + within, p, n);
        if (ret) return ret;
        offset += (uint32_t)n; p += n; bytes -= n;
    }
    return 0;
}
int audio_recorder_store_load(struct audio_recorder_store *s, uint32_t id, void *data, size_t capacity, size_t *size)
{
    if (!data || !size) return -EINVAL;
    *size = 0;
    struct audio_recorder_reader r;
    int ret = audio_recorder_reader_open(s, id, &r);
    if (ret) return ret;
    if (capacity < r.entry.length) return -ENOBUFS;
    uint32_t crc = 0;
    for (uint32_t offset = 0; offset < r.entry.length;) {
        size_t n = r.entry.length - offset;
        if (n > 512U) n = 512U;
        ret = audio_recorder_reader_read(&r, offset, (uint8_t *)data + offset, n);
        if (ret) return ret;
        crc = audio_recorder_crc32(crc, (uint8_t *)data + offset, n);
        offset += (uint32_t)n; yield(s);
    }
    if (crc != r.entry.crc) return -EBADMSG;
    *size = r.entry.length;
    return 0;
}
int audio_recorder_store_delete(struct audio_recorder_store *s, uint32_t id)
{
    if (!s || s->stream_slot >= 0) return -EBUSY;
    for (unsigned i = 0; i < s->count; ++i) {
        struct audio_recorder_entry *e = &s->entries[i];
        if (e->clip.id != id) continue;
        uint8_t h[64];
        int ret = s->io.read(s->io.context, base(e->slot), h, sizeof(h));
        if (ret) return ret;
        uint32_t offset;
        if (e->legacy) {
            if (!(legacy_valid(h, PCM_MAGIC) || legacy_valid(h, OPUS_MAGIC)) || get32(h + 8) != id) return -EBADMSG;
            offset = base(e->slot) + 28U;
        } else {
            if (!block_valid(h) || get32(h + 4) != id || get32(h + 8)) return -EBADMSG;
            offset = base(e->slot) + 24U;
        }
        uint8_t zero[4] = {0};
        int written = s->io.write(s->io.context, offset, zero, sizeof(zero));
        ret = s->io.read(s->io.context, offset, h, sizeof(zero));
        if (ret) return ret;
        if (get32(h) != 0) return written ? written : -EIO;
        return scan(s);
    }
    return -ENOENT;
}
