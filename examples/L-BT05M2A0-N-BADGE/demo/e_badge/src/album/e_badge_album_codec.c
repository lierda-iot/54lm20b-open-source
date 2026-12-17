#include "e_badge_album_codec_priv.h"
_Static_assert(sizeof(struct eb_album_decoder) <= EB_ALBUM_AUX_BYTES, "Album auxiliary budget");
uint32_t eb_album_crc32(uint32_t crc, const void *data, size_t size)
{
    /* Reflected IEEE CRC-32, four bits per lookup. */
    static const uint32_t table[16] = {
        0x00000000U, 0x1db71064U, 0x3b6e20c8U, 0x26d930acU,
        0x76dc4190U, 0x6b6b51f4U, 0x4db26158U, 0x5005713cU,
        0xedb88320U, 0xf00f9344U, 0xd6d6a3e8U, 0xcb61b38cU,
        0x9b64c2b0U, 0x86d3d2d4U, 0xa00ae278U, 0xbdbdf21cU,
    };
    const uint8_t *p = data;
    crc = ~crc;
    while (size--)
    {
        crc ^= *p++;
        crc = (crc >> 4) ^ table[crc & 15U];
        crc = (crc >> 4) ^ table[crc & 15U];
    }
    return ~crc;
}
int eb_album_seek(struct eb_album_decoder *d, uint32_t pos)
{
    if (pos > d->io.size)
    {
        return d->error = -EBADMSG;
    }
    d->pos = pos;
    return 0;
}
int eb_album_read(struct eb_album_decoder *d, void *buffer, size_t size)
{
    uint8_t *out = buffer;
    if (d->error)
    {
        return d->error;
    }
    if (d->pos > d->io.size || size > d->io.size - d->pos)
    {
        return d->error = -EBADMSG;
    }
    while (size)
    {
        if (d->io.cancelled && d->io.cancelled(d->io.context))
        {
            return d->error = -ECANCELED;
        }
        if (d->pos < d->cache_offset || d->pos >= d->cache_offset + d->cache_size)
        {
            /* Count each flash byte once, including the header that delta_init
             * revisits in the first cache line. Never accept a gap in the CRC. */
            bool verify = d->io.verify_delta && !d->loops;
            if (verify && d->pos != d->cache_offset + d->cache_size)
            { return d->error = -EBADMSG; }
            d->cache_offset = d->pos;
            d->cache_size = d->io.size - d->pos;
            if (d->cache_size > d->cache_capacity)
            {
                d->cache_size = d->cache_capacity;
            }
            int ret = d->io.read(d->io.context, d->pos, d->cache, d->cache_size);
            if (ret)
            {
                return d->error = ret;
            }
            if (verify)
            {
                d->stream_crc = eb_album_crc32(d->stream_crc, d->cache, d->cache_size);
                if (d->cache_offset + d->cache_size == d->io.size &&
                    d->stream_crc != d->io.expected_crc)
                { return d->error = -EBADMSG; }
            }
        }
        size_t offset = d->pos - d->cache_offset;
        size_t n = d->cache_size - offset;
        if (n > size)
        {
            n = size;
        }
        if (out)
        {
            memcpy(out, d->cache + offset, n);
            out += n;
        }
        size -= n;
        d->pos += n;
    }
    return 0;
}
int eb_album_byte(struct eb_album_decoder *d)
{
    if (d->error) { return d->error; }
    /* Cancellation is still checked on every cache refill (at most 512 bytes).
     * Reading a cached LZW byte does not need memcpy or a second I/O wrapper. */
    if (d->pos >= d->cache_offset && d->pos - d->cache_offset < d->cache_size)
    { return d->cache[d->pos++ - d->cache_offset]; }
    uint8_t value = 0;
    int ret = eb_album_read(d, &value, 1);
    return ret ? ret : value;
}
uint16_t eb_album_le16(const uint8_t *p)
{
    return (uint16_t)p[0] | (uint16_t)p[1] << 8;
}
uint16_t eb_album_rgb(unsigned r, unsigned g, unsigned b)
{
    return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
}
void eb_album_dimensions(struct eb_album_decoder *d)
{
    unsigned limit = d->width > d->height ? d->width : d->height;
    d->out_width = d->width;
    d->out_height = d->height;
    if (limit > EB_ALBUM_SIDE)
    {
        d->out_width = (uint32_t)d->width * EB_ALBUM_SIDE / limit;
        d->out_height = (uint32_t)d->height * EB_ALBUM_SIDE / limit;
        if (!d->out_width) { d->out_width = 1; }
        if (!d->out_height) { d->out_height = 1; }
    }
}
void eb_album_fill(struct eb_album_decoder *d, uint16_t *pixels, uint16_t color)
{
    (void)d;
    for (unsigned i = 0; i < EB_ALBUM_CANVAS_PIXELS; ++i)
    {
        pixels[i] = color;
    }
}
void eb_album_pixel(struct eb_album_decoder *d, uint16_t *pixels, unsigned x, unsigned y, uint16_t color)
{
    unsigned dx = ((x + 1U) * d->out_width - 1U) / d->width;
    unsigned dy = ((y + 1U) * d->out_height - 1U) / d->height;
    if (dx < d->out_width && dy < d->out_height &&
        dx * d->width / d->out_width == x && dy * d->height / d->out_height == y)
    {
        eb_album_canvas_pixel(pixels, d->out_width, d->out_height, dx, dy, color);
    }
}
static int eb_gif_blocks(struct eb_album_decoder *d)
{
    for (;;)
    {
        int n = eb_album_byte(d);
        if (n <= 0) { return n; }
        if (eb_album_seek(d, d->pos + (uint32_t)n)) { return d->error; }
    }
}
/* Parse one descriptor, leaving pos at its LZW minimum code size. */
static int eb_gif_descriptor(struct eb_album_decoder *d, struct eb_gif_frame *f)
{
    memset(f, 0, sizeof(*f));
    for (;;)
    {
        int tag = eb_album_byte(d);
        if (tag < 0) { return tag; }
        if (tag == 0x3b) { return 0; }
        if (tag == 0x21)
        {
            int label = eb_album_byte(d);
            if (label < 0) { return label; }
            if (label == 0xf9)
            {
                uint8_t gce[6];
                if (eb_album_read(d, gce, sizeof(gce))) { return d->error; }
                if (gce[0] != 4 || gce[5] || (gce[1] & 0xe0) || ((gce[1] >> 2) & 7) > 3)
                { return -ENOTSUP; }
                f->disposal = (gce[1] >> 2) & 7;
                f->transparent = gce[1] & 1;
                f->transparent_index = gce[4];
                f->delay = eb_album_le16(gce + 2);
            }
            else if (label == 0xff)
            {
                int n = eb_album_byte(d);
                uint8_t app[11];
                if (n != 11 || eb_album_read(d, app, 11)) { return -EBADMSG; }
                if (!memcmp(app, "NETSCAPE2.0", 11) || !memcmp(app, "ANIMEXTS1.0", 11))
                {
                    uint8_t loop[5];
                    if (eb_album_read(d, loop, 5)) { return d->error; }
                    if (loop[0] != 3 || loop[1] != 1 || loop[4]) { return -EBADMSG; }
                    d->repeat = eb_album_le16(loop + 2);
                }
                else if (eb_gif_blocks(d)) { return d->error ? d->error : -EBADMSG; }
            }
            else
            {
                if (label == 1) { return -ENOTSUP; } /* Plain Text rendering. */
                if (eb_gif_blocks(d)) { return d->error ? d->error : -EBADMSG; }
            }
            continue;
        }
        if (tag != 0x2c) { return -EBADMSG; }
        uint8_t h[9];
        if (eb_album_read(d, h, 9)) { return d->error; }
        f->x = eb_album_le16(h); f->y = eb_album_le16(h + 2);
        f->width = eb_album_le16(h + 4); f->height = eb_album_le16(h + 6);
        if (!f->width || !f->height || f->x + f->width > d->width || f->y + f->height > d->height)
        { return -EBADMSG; }
        f->interlaced = (h[8] & 0x40) != 0;
        d->gif.local_count = 0;
        if (h[8] & 0x80)
        {
            d->gif.local_count = 2U << (h[8] & 7);
            if (eb_album_read(d, d->gif.local, 3U * d->gif.local_count)) { return d->error; }
        }
        if (!d->gif.local_count && !d->gif.global_count) { return -EBADMSG; }
        return 1;
    }
}
struct eb_gif_bits
{
    uint32_t bits;
    unsigned available, remaining;
    bool ended;
};
static int eb_gif_code(struct eb_album_decoder *d, struct eb_gif_bits *b, unsigned width)
{
    while (b->available < width)
    {
        if (!b->remaining)
        {
            int n = eb_album_byte(d);
            if (n < 0) { return n; }
            if (!n) { b->ended = true; return -EBADMSG; }
            b->remaining = n;
        }
        int v = eb_album_byte(d);
        if (v < 0) { return v; }
        --b->remaining;
        b->bits |= (uint32_t)v << b->available;
        b->available += 8;
    }
    int code = b->bits & ((1U << width) - 1U);
    b->bits >>= width;
    b->available -= width;
    return code;
}
static int eb_gif_lzw(struct eb_album_decoder *d, const struct eb_gif_frame *f, uint16_t *pixels)
{
    int minimum = eb_album_byte(d);
    if (minimum < 2 || minimum > 8) { return -EBADMSG; }
    unsigned clear = 1U << minimum, end = clear + 1U, next = end + 1U;
    unsigned width = minimum + 1U, first = 0, count = 0, column = 0, row = 0, pass = 0;
    int old = -1;
    bool saw_clear = false;
    struct eb_gif_bits bits = {0};
    const uint8_t *palette = d->gif.local_count ? d->gif.local : d->gif.global;
    unsigned colors = d->gif.local_count ? d->gif.local_count : d->gif.global_count;
    for (unsigned i = 0; i < colors; ++i)
    { d->gif.colors[i] = eb_album_rgb(palette[i * 3U], palette[i * 3U + 1U], palette[i * 3U + 2U]); }
    struct eb_album_span span;
    eb_album_canvas_span(pixels, d->out_width, d->out_height, f->x, f->y, f->width, &span);
    static const uint8_t starts[] = {0, 4, 2, 1}, steps[] = {8, 8, 4, 2};
    for (;;)
    {
        int input = eb_gif_code(d, &bits, width);
        if (input < 0) { return input; }
        if ((unsigned)input == clear)
        {
            width = minimum + 1U; next = end + 1U; old = -1; saw_clear = true;
            continue;
        }
        if (!saw_clear) { return -EBADMSG; }
        if ((unsigned)input == end) { break; }
        unsigned code = input, top = 0;
        if (code >= next)
        {
            if (code != next || old < 0) { return -EBADMSG; }
            d->gif.stack[top++] = first;
            code = old;
        }
        while (code >= clear)
        {
            if (code >= next || top >= sizeof(d->gif.stack) - 1U) { return -EBADMSG; }
            d->gif.stack[top++] = d->gif.suffix[code];
            unsigned parent = d->gif.prefix[code];
            if (parent >= code) { return -EBADMSG; }
            code = parent;
        }
        first = code;
        d->gif.stack[top++] = first;
        while (top)
        {
            unsigned index = d->gif.stack[--top];
            if (count >= (unsigned)f->width * f->height || index >= colors) { return -EBADMSG; }
            if ((!f->transparent || index != f->transparent_index) && column >= span.first && column < span.end)
            {
                /* GIFs are bounded to 360px: no scaling divisions per pixel.
                 * The clipped row span and RGB565 palette are prepared once. */
                span.pixels[column - span.first] = d->gif.colors[index];
            }
            ++count;
            if (++column == f->width)
            {
                column = 0;
                if (f->interlaced)
                {
                    row += steps[pass];
                    while (row >= f->height && pass < 3) { row = starts[++pass]; }
                }
                else { ++row; }
                if (count < (unsigned)f->width * f->height)
                { eb_album_canvas_span(pixels, d->out_width, d->out_height, f->x, f->y + row, f->width, &span); }
            }
        }
        if (old >= 0 && next < 4096)
        {
            d->gif.prefix[next] = old; d->gif.suffix[next] = first;
            if (++next == (1U << width) && width < 12) { ++width; }
        }
        old = input;
    }
    if (count != (unsigned)f->width * f->height) { return -EBADMSG; }
    if (eb_album_seek(d, d->pos + bits.remaining)) { return d->error; }
    return eb_gif_blocks(d);
}
static void eb_gif_clear(struct eb_album_decoder *d, uint16_t *pixels, const struct eb_gif_frame *f)
{
    uint16_t color = f->transparent && f->transparent_index == d->gif.background_index ?
        d->background : d->gif.background_color;
    for (unsigned y = 0; y < d->out_height; ++y)
    {
        unsigned sy = y * d->height / d->out_height;
        if (sy < f->y || sy >= f->y + f->height) { continue; }
        for (unsigned x = 0; x < d->out_width; ++x)
        {
            unsigned sx = x * d->width / d->out_width;
            if (sx >= f->x && sx < f->x + f->width)
            { eb_album_canvas_pixel(pixels, d->out_width, d->out_height, x, y, color); }
        }
    }
}
/* Disposal 3 restores the pre-frame canvas. Reconstruct persistent state by
 * replaying earlier retained frames; do not reserve a third full framebuffer. */
static int eb_gif_restore(struct eb_album_decoder *d, uint16_t *pixels)
{
    uint32_t resume = d->pos;
    eb_album_fill(d, pixels, d->background);
    if (eb_album_seek(d, d->start)) { return d->error; }
    for (uint32_t i = 0; i < d->index; ++i)
    {
        struct eb_gif_frame f;
        int ret = eb_gif_descriptor(d, &f);
        if (ret != 1) { return ret < 0 ? ret : -EBADMSG; }
        if (!i && (!f.transparent || f.transparent_index != d->gif.background_index))
        { eb_album_fill(d, pixels, d->gif.background_color); }
        if (f.disposal == 0 || f.disposal == 1)
        {
            ret = eb_gif_lzw(d, &f, pixels);
        }
        else
        {
            if (eb_album_byte(d) < 0) { return d->error; }
            ret = eb_gif_blocks(d);
            if (f.disposal == 2) { eb_gif_clear(d, pixels, &f); }
        }
        if (ret) { return ret; }
    }
    return eb_album_seek(d, resume);
}
static int eb_gif_init(struct eb_album_decoder *d, const uint8_t *h)
{
    d->width = eb_album_le16(h + 6); d->height = eb_album_le16(h + 8);
    if (!d->width || !d->height || d->width > EB_ALBUM_GIF_MAX || d->height > EB_ALBUM_GIF_MAX)
    { return -E2BIG; }
    eb_album_dimensions(d);
    d->gif.background_index = h[11];
    d->gif.background_color = d->background;
    d->repeat = UINT32_MAX; /* No loop extension: play once. */
    d->pos = 13;
    if (h[10] & 0x80)
    {
        d->gif.global_count = 2U << (h[10] & 7);
        if (eb_album_read(d, d->gif.global, d->gif.global_count * 3U)) { return d->error; }
        if (h[11] >= d->gif.global_count) { return -EBADMSG; }
        const uint8_t *rgb = d->gif.global + h[11] * 3U;
        d->gif.background_color = eb_album_rgb(rgb[0], rgb[1], rgb[2]);
    }
    d->start = d->pos;
    for (;;)
    {
        struct eb_gif_frame f;
        int ret = eb_gif_descriptor(d, &f);
        if (ret < 0) { return ret; }
        if (!ret) { break; }
        if (++d->frames > 4096) { return -E2BIG; }
        int minimum = eb_album_byte(d);
        if (minimum < 2 || minimum > 8) { return -EBADMSG; }
        if (eb_gif_blocks(d)) { return d->error ? d->error : -EBADMSG; }
    }
    if (!d->frames) { return -EBADMSG; }
    return eb_album_seek(d, d->start);
}
int eb_album_codec_open(struct eb_album_decoder **out, const struct eb_album_io *io,
                        void *work, size_t work_size, void *aux, size_t aux_size, uint16_t background)
{
    if (!out || !io || !io->read || !work || !aux || work_size < EB_ALBUM_WORK_BYTES ||
        aux_size < sizeof(struct eb_album_decoder) || (uintptr_t)work % 4 ||
        (uintptr_t)aux % _Alignof(struct eb_album_decoder)) { return -EINVAL; }
    *out = NULL;
    struct eb_album_decoder *d = aux;
    memset(d, 0, sizeof(*d));
    d->io = *io; d->background = background;
    d->pixels = work;
    d->scratch = (uint8_t *)work + EB_ALBUM_CANVAS_BYTES;
    d->cache = d->small_cache;
    d->cache_capacity = sizeof(d->small_cache);
    if (io->verify_delta)
    {
        d->cache = (uint8_t *)d->scratch + EB_ALBUM_SCRATCH_BYTES - EB_DELTA_CACHE_BYTES;
        d->cache_capacity = EB_DELTA_CACHE_BYTES;
    }
    d->gif.prefix = d->scratch;
    d->gif.suffix = (uint8_t *)(d->gif.prefix + 4096);
    uint8_t h[13];
    if (eb_album_read(d, h, sizeof(h))) { return d->error; }
    if (io->verify_delta && memcmp(h, EB_DELTA_MAGIC, 4)) { return -EBADMSG; }
    int ret;
    if (!memcmp(h, "GIF87a", 6) || !memcmp(h, "GIF89a", 6))
    {
        d->format = EB_ALBUM_GIF; ret = eb_gif_init(d, h);
    }
    else if (!memcmp(h, "\x89PNG\r\n\x1a\n", 8))
    {
        d->format = EB_ALBUM_PNG; ret = eb_album_seek(d, 8);
    }
    else if (!memcmp(h, EB_DELTA_MAGIC, 4))
    {
        d->format = EB_ALBUM_DELTA;
        ret = eb_album_delta_init(d);
    }
    else { return -ENOTSUP; }
    if (ret) { return ret; }
    *out = d;
    return 0;
}
int eb_album_codec_next(struct eb_album_decoder *d, struct eb_album_frame *frame)
{
    if (!d || !frame) { return -EINVAL; }
    if (d->io.cancelled && d->io.cancelled(d->io.context)) { return -ECANCELED; }
    if (d->format != EB_ALBUM_PNG && d->index == d->frames)
    {
        if (d->frames == 1 || d->repeat == UINT32_MAX ||
            (d->repeat && d->loops >= d->repeat)) { return 0; }
        ++d->loops;
        d->index = 0;
        if (eb_album_seek(d, d->start)) { return d->error; }
    }
    *frame = (struct eb_album_frame){.pixels = d->pixels, .format = d->format,
        .background = d->background, .animated = d->frames > 1};
    if (d->format == EB_ALBUM_PNG)
    {
        if (d->index) { return 0; }
        int ret = eb_album_png(d);
        if (ret) { return ret; }
    }
    else if (d->format == EB_ALBUM_DELTA)
    {
        int ret = eb_album_delta_next(d, frame);
        if (ret) { return ret; }
    }
    else
    {
        uint16_t *back = d->pixels;
        if (!d->index) { eb_album_fill(d, back, d->background); }
        else
        {
            if (d->gif.last.disposal == 2) { eb_gif_clear(d, back, &d->gif.last); }
            else if (d->gif.last.disposal == 3)
            {
                int ret = eb_gif_restore(d, back);
                if (ret) { return ret; }
            }
        }
        struct eb_gif_frame f;
        int ret = eb_gif_descriptor(d, &f);
        if (ret != 1) { return ret < 0 ? ret : -EBADMSG; }
        if (!d->index && (!f.transparent || f.transparent_index != d->gif.background_index))
        { eb_album_fill(d, back, d->gif.background_color); }
        ret = eb_gif_lzw(d, &f, back);
        if (ret) { return ret; }
        d->gif.last = f;
        frame->delay_ms = f.delay ? (uint32_t)f.delay * 10U : 100U;
    }
    frame->width = d->out_width;
    frame->height = d->out_height;
    frame->index = ++d->index;
    return 1;
}
