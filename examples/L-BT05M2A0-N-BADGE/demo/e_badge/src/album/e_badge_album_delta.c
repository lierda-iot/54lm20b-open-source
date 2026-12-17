#include "e_badge_album_codec_priv.h"

/* EBD1: little-endian RGB565 strips with optional byte-per-pixel coverage.
 * Each independent LZ4 block fits beside its output in the existing scratch. */
#define EB_BLOCK_PIXELS (EB_ALBUM_SIDE * EB_DELTA_ROWS)
#define EB_BLOCK_BYTES (EB_BLOCK_PIXELS * 3U)
#define EB_BLOCK_LZ4 1U
#define EB_BLOCK_ALPHA 2U
_Static_assert(2U * EB_BLOCK_BYTES + EB_DELTA_CACHE_BYTES <= EB_ALBUM_SCRATCH_BYTES,
               "Delta buffers must not overlap the read cache");

/* Both input and output are bounded by EB_BLOCK_BYTES. */
static int eb_lz4_length(const uint8_t **src, const uint8_t *end, unsigned nibble)
{
    unsigned length = nibble;
    if (nibble == 15)
    {
        uint8_t extra;
        do
        {
            if (*src == end) { return -EBADMSG; }
            extra = *(*src)++;
            length += extra;
            if (length > EB_BLOCK_BYTES) { return -EBADMSG; }
        } while (extra == 255);
    }
    return (int)length;
}

static int eb_lz4_decode(const uint8_t *src, unsigned size, uint8_t *dst, unsigned expected)
{
    const uint8_t *end = src + size;
    unsigned written = 0;
    while (src < end)
    {
        uint8_t token = *src++;
        int literals = eb_lz4_length(&src, end, token >> 4);
        if (literals < 0 || literals > end - src || (unsigned)literals > expected - written)
        { return -EBADMSG; }
        memcpy(dst + written, src, literals);
        src += literals;
        written += literals;
        if (src == end) { return written == expected ? 0 : -EBADMSG; }
        if (end - src < 2) { return -EBADMSG; }
        unsigned offset = eb_album_le16(src);
        src += 2;
        int match = eb_lz4_length(&src, end, token & 15);
        if (!offset || offset > written || match < 0 || (unsigned)match + 4U > expected - written)
        { return -EBADMSG; }
        /* A match can read bytes just produced by the very same match. */
        unsigned remaining = (unsigned)match + 4U;
        while (remaining)
        {
            unsigned chunk = offset < remaining ? offset : remaining;
            memcpy(dst + written, dst + written - offset, chunk);
            written += chunk;
            remaining -= chunk;
            offset += chunk;
        }
    }
    return -EBADMSG;
}

int eb_album_delta_init(struct eb_album_decoder *d)
{
    uint8_t h[10];
    if (eb_album_seek(d, 4) || eb_album_read(d, h, sizeof(h))) { return d->error; }
    d->width = eb_album_le16(h);
    d->height = eb_album_le16(h + 2);
    d->frames = eb_album_le16(h + 4);
    d->repeat = eb_album_le16(h + 6) | ((uint32_t)eb_album_le16(h + 8) << 16);
    if (!d->width || d->width > EB_ALBUM_SIDE || !d->height || d->height > EB_ALBUM_SIDE ||
        !d->frames || d->frames > 4096 || (d->repeat > UINT16_MAX && d->repeat != UINT32_MAX))
    { return -EBADMSG; }
    eb_album_dimensions(d);
    d->start = d->pos;
    return 0;
}

static int eb_delta_apply(struct eb_album_decoder *d, const struct eb_album_rect *r,
                          unsigned flags, unsigned size)
{
    unsigned pixels = r->width * r->height;
    bool alpha = flags & EB_BLOCK_ALPHA;
    unsigned expected = pixels * (alpha ? 3U : 2U);
    uint8_t *raw = d->scratch;
    if ((flags & ~(EB_BLOCK_ALPHA | EB_BLOCK_LZ4)) || !size || size > expected)
    { return -EBADMSG; }
    if (flags & EB_BLOCK_LZ4)
    {
        uint8_t *compressed = raw + EB_BLOCK_BYTES;
        if (eb_album_read(d, compressed, size)) { return d->error; }
        int ret = eb_lz4_decode(compressed, size, raw, expected);
        if (ret) { return ret; }
    }
    else
    {
        if (size != expected) { return -EBADMSG; }
        if (eb_album_read(d, raw, size)) { return d->error; }
    }
    const uint8_t *coverage = raw + pixels * 2U;
    for (unsigned row = 0; row < r->height; ++row)
    {
        struct eb_album_span span;
        eb_album_canvas_span(d->pixels, d->width, d->height, r->x, r->y + row, r->width, &span);
        if (!span.pixels) { continue; }
        unsigned start = row * r->width + span.first;
        unsigned count = span.end - span.first;
        /* nRF54 and the album canvas both use little-endian RGB565. */
        memcpy(span.pixels, raw + 2U * start, 2U * count);
        if (alpha)
        {
            for (unsigned i = 0; i < count; ++i)
            {
                if (!coverage[start + i]) { span.pixels[i] = d->background; }
            }
        }
    }
    return 0;
}

int eb_album_delta_next(struct eb_album_decoder *d, struct eb_album_frame *frame)
{
    uint8_t header[4];
    if (eb_album_read(d, header, sizeof(header))) { return d->error; }
    unsigned delay = eb_album_le16(header);
    unsigned count = eb_album_le16(header + 2);
    if (!delay || count > EB_DELTA_BLOCKS) { return -EBADMSG; }
    unsigned next_y = 0;
    for (unsigned i = 0; i < count; ++i)
    {
        uint8_t h[12];
        if (eb_album_read(d, h, sizeof(h))) { return d->error; }
        struct eb_album_rect *r = &d->dirty[i];
        r->x = eb_album_le16(h);
        r->y = eb_album_le16(h + 2);
        r->width = eb_album_le16(h + 4);
        r->height = eb_album_le16(h + 6);
        if (!r->width || !r->height || r->height > EB_DELTA_ROWS || r->y < next_y ||
            r->x + r->width > d->width || r->y + r->height > d->height)
        { return -EBADMSG; }
        /* The key frame must overwrite every row, including on loop restart. */
        if (!d->index && (r->x || r->width != d->width || r->y != next_y))
        { return -EBADMSG; }
        int ret = eb_delta_apply(d, r, eb_album_le16(h + 8), eb_album_le16(h + 10));
        if (ret) { return ret; }
        next_y = r->y + r->height;
    }
    if ((!d->index && next_y != d->height) || (d->index + 1 == d->frames && d->pos != d->io.size))
    { return -EBADMSG; }
    frame->delay_ms = delay * 10U;
    frame->dirty = d->dirty;
    frame->dirty_count = count;
    return 0;
}
