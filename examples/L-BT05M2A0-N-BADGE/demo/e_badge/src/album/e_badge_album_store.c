#include "e_badge_album_store.h"
#include <errno.h>
#include <string.h>
static uint32_t eb_store_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static void eb_store_put(uint8_t *p, uint32_t n)
{
    for (unsigned i = 0; i < 4; ++i) { p[i] = n >> (8U * i); }
}
static int eb_store_index(struct eb_album_store *s)
{
    uint8_t h[64];
    int ret = s->io.read(s->io.context, EB_ALBUM_DATA, h, 32);
    if (ret) { return ret; }
    uint32_t count = eb_store_u32(h + 8);
    if (memcmp(h, "EBAL", 4) || eb_store_u32(h + 4) != 1 || !count || count > EB_ALBUM_MAX_FILES ||
        eb_store_u32(h + 12) != s->length || eb_store_u32(h + 28) != eb_album_crc32(0, h, 28))
    { return -EBADMSG; }
    uint32_t end = 32U + count * 64U;
    if (end > s->length) { return -EBADMSG; }
    for (unsigned i = 0; i < count; ++i)
    {
        ret = s->io.read(s->io.context, EB_ALBUM_DATA + 32U + i * 64U, h, 64);
        if (ret) { return ret; }
        struct eb_album_entry *e = &s->entries[i];
        e->offset = eb_store_u32(h); e->size = eb_store_u32(h + 4); e->crc = eb_store_u32(h + 8);
        e->format = (uint16_t)h[12] | (uint16_t)h[13] << 8;
        if (e->offset < end || e->offset > s->length || e->size < 13 || e->size > s->length - e->offset ||
            e->offset % 4 || (e->format != EB_ALBUM_PNG && e->format != EB_ALBUM_GIF &&
                              e->format != EB_ALBUM_DELTA) ||
            !h[16] || !memchr(h + 16, 0, 48)) { return -EBADMSG; }
        memcpy(e->name, h + 16, 48);
        end = e->offset + e->size;
        uint8_t magic[8];
        ret = s->io.read(s->io.context, EB_ALBUM_DATA + e->offset, magic, 8);
        if (ret) { return ret; }
        bool png = !memcmp(magic, "\x89PNG\r\n\x1a\n", 8);
        bool gif = !memcmp(magic, "GIF87a", 6) || !memcmp(magic, "GIF89a", 6);
        if ((e->format == EB_ALBUM_PNG && !png) || (e->format == EB_ALBUM_GIF && !gif) ||
            (e->format == EB_ALBUM_DELTA && memcmp(magic, EB_DELTA_MAGIC, 4)))
        { return -EBADMSG; }
    }
    s->count = count;
    return 0;
}
int eb_album_store_init(struct eb_album_store *s, const struct eb_album_store_io *io)
{
    if (!s || !io || !io->read || !io->write || !io->erase) { return -EINVAL; }
    memset(s, 0, sizeof(*s)); s->io = *io;
    uint8_t h[32];
    int ret = io->read(io->context, 0, h, 32);
    if (ret) { return ret; }
    if (memcmp(h, "ALB1", 4) || eb_store_u32(h + 4) != 1 ||
        eb_store_u32(h + 24) != eb_album_crc32(0, h, 24)) { return 0; }
    s->owned = true; s->length = eb_store_u32(h + 8); s->expected_crc = eb_store_u32(h + 12);
    if (eb_store_u32(h + 28) != EB_ALBUM_COMMIT) { return 0; }
    if (s->length < 96 || s->length > EB_ALBUM_BYTES - EB_ALBUM_DATA) { return -EBADMSG; }
    ret = eb_store_index(s);
    if (!ret) { s->committed = true; }
    return ret;
}
int eb_album_store_begin(struct eb_album_store *s, uint32_t size, uint32_t crc, bool consent)
{
    if (!s || size < 96 || size > EB_ALBUM_BYTES - EB_ALBUM_DATA) { return -EINVAL; }
    if (s->active) { return -EBUSY; }
    if (!consent) { return -EACCES; } /* Every replacement requires explicit consent. */
    s->committed = s->owned = false; s->count = 0;
    for (uint32_t pos = 0; pos < EB_ALBUM_BYTES; pos += 4096)
    {
        int ret = s->io.erase(s->io.context, pos, 4096);
        if (ret) { return ret; }
        if (s->io.yield) { s->io.yield(s->io.context); }
    }
    uint8_t h[32]; memset(h, 0xff, 32);
    memcpy(h, "ALB1", 4); eb_store_put(h + 4, 1); eb_store_put(h + 8, size); eb_store_put(h + 12, crc);
    eb_store_put(h + 24, eb_album_crc32(0, h, 24));
    int ret = s->io.write(s->io.context, 0, h, 28);
    if (ret) { return ret; }
    s->length = size; s->expected_crc = crc; s->cursor = s->crc = 0;
    s->active = s->owned = true;
    return 0;
}
int eb_album_store_append(struct eb_album_store *s, uint32_t offset, const void *data, size_t size)
{
    if (!s || !s->active || !data || !size || size > 512 || offset != s->cursor ||
        size > s->length - s->cursor) { return -EINVAL; }
    uint8_t check[512];
    int ret = s->io.write(s->io.context, EB_ALBUM_DATA + offset, data, size);
    if (!ret) { ret = s->io.read(s->io.context, EB_ALBUM_DATA + offset, check, size); }
    if (!ret && memcmp(check, data, size)) { ret = -EBADMSG; }
    if (ret) { return ret; }
    s->crc = eb_album_crc32(s->crc, data, size); s->cursor += size;
    return 0;
}
int eb_album_store_finish(struct eb_album_store *s)
{
    if (!s || !s->active || s->cursor != s->length) { return -EPIPE; }
    if (s->crc != s->expected_crc) { return -EBADMSG; }
    int ret = eb_store_index(s);
    if (ret) { s->count = 0; return ret; }
    uint8_t marker[4], check[4]; eb_store_put(marker, EB_ALBUM_COMMIT);
    ret = s->io.write(s->io.context, 28, marker, 4);
    if (!ret) { ret = s->io.read(s->io.context, 28, check, 4); }
    if (!ret && memcmp(marker, check, 4)) { ret = -EBADMSG; }
    if (ret) { s->count = 0; return ret; }
    s->active = false; s->committed = true;
    return 0;
}
void eb_album_store_abort(struct eb_album_store *s)
{
    s->active = false; s->committed = false; s->count = 0;
}
int eb_album_store_read(struct eb_album_store *s, unsigned index, uint32_t offset, void *data, size_t size)
{
    if (!s || !s->committed || index >= s->count || !data || offset > s->entries[index].size ||
        size > s->entries[index].size - offset) { return -EINVAL; }
    return s->io.read(s->io.context, EB_ALBUM_DATA + s->entries[index].offset + offset, data, size);
}
int eb_album_store_prepare(struct eb_album_store *s, unsigned index, struct eb_album_io *io)
{
    if (!io) { return -EINVAL; }
    if (!s || !s->committed || index >= s->count) { return -ENOENT; }
    io->size = s->entries[index].size;
    io->expected_crc = s->entries[index].crc;
    io->verify_delta = s->entries[index].format == EB_ALBUM_DELTA;
    if (io->verify_delta) { return 0; }

    /* The legacy codecs can seek or skip data, so verify before decoding. */
    uint32_t crc = 0; uint8_t block[512];
    for (uint32_t pos = 0; pos < io->size;)
    {
        if (io->cancelled && io->cancelled(io->context)) { return -ECANCELED; }
        size_t n = io->size - pos;
        if (n > sizeof(block)) { n = sizeof(block); }
        int ret = eb_album_store_read(s, index, pos, block, n);
        if (ret) { return ret; }
        crc = eb_album_crc32(crc, block, n); pos += n;
        if (s->io.yield) { s->io.yield(s->io.context); }
    }
    return crc == io->expected_crc ? 0 : -EBADMSG;
}
