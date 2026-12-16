#include "e_badge_album_codec_priv.h"
#include "miniz_tinfl.h"
struct eb_png
{
    tinfl_decompressor inflate;
    uint8_t dictionary[32768], rows[2][EB_ALBUM_SOURCE_MAX * 8U + 1U];
    uint8_t palette[256][4], input[512];
    uint32_t length, crc;
    uint8_t type[4], depth, color, channels, interlace;
    uint16_t palette_count, transparent[3];
    bool have_transparent, have_palette, have_idat, done, input_end;
    size_t input_pos, input_size, dict_pos, output_pos, output_end;
};
_Static_assert(sizeof(struct eb_png) <= EB_ALBUM_SCRATCH_BYTES, "PNG scratch budget");
static uint32_t eb_png_be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}
static int eb_png_chunk(struct eb_album_decoder *d, struct eb_png *p)
{
    uint8_t h[8];
    int ret = eb_album_read(d, h, 8);
    if (ret) { return ret; }
    p->length = eb_png_be32(h);
    memcpy(p->type, h + 4, 4);
    if (d->io.size - d->pos < 4 || p->length > d->io.size - d->pos - 4U) { return -EBADMSG; }
    p->crc = eb_album_crc32(0, p->type, 4);
    return 0;
}
static int eb_png_data(struct eb_album_decoder *d, struct eb_png *p, void *buffer, size_t size)
{
    if (size > p->length) { return -EBADMSG; }
    int ret = eb_album_read(d, buffer, size);
    if (!ret)
    {
        p->length -= size;
        p->crc = eb_album_crc32(p->crc, buffer, size);
    }
    return ret;
}
static int eb_png_crc(struct eb_album_decoder *d, struct eb_png *p)
{
    uint8_t crc[4];
    int ret = eb_album_read(d, crc, 4);
    return ret ? ret : p->length || eb_png_be32(crc) != p->crc ? -EBADMSG : 0;
}
static int eb_png_skip(struct eb_album_decoder *d, struct eb_png *p)
{
    uint8_t block[64];
    while (p->length)
    {
        size_t n = p->length < sizeof(block) ? p->length : sizeof(block);
        int ret = eb_png_data(d, p, block, n);
        if (ret) { return ret; }
    }
    return eb_png_crc(d, p);
}
/* Input is the concatenation of IDAT chunks, with each chunk CRC verified. */
static int eb_png_input(struct eb_album_decoder *d, struct eb_png *p)
{
    while (!p->length)
    {
        int ret = eb_png_crc(d, p);
        if (!ret) { ret = eb_png_chunk(d, p); }
        if (ret) { return ret; }
        if (memcmp(p->type, "IDAT", 4)) { p->input_end = true; return 0; }
    }
    size_t n = p->length < sizeof(p->input) ? p->length : sizeof(p->input);
    int ret = eb_png_data(d, p, p->input, n);
    if (ret) { return ret; }
    p->input_pos = 0; p->input_size = n;
    return 1;
}
static int eb_png_raw(struct eb_album_decoder *d, struct eb_png *p)
{
    while (p->output_pos == p->output_end)
    {
        if (p->done) { return -ENODATA; }
        if (p->input_pos == p->input_size && !p->input_end)
        {
            int ret = eb_png_input(d, p);
            if (ret < 0) { return ret; }
        }
        if (p->dict_pos == sizeof(p->dictionary)) { p->dict_pos = 0; }
        size_t in = p->input_size - p->input_pos;
        size_t out = sizeof(p->dictionary) - p->dict_pos;
        unsigned flags = TINFL_FLAG_PARSE_ZLIB_HEADER;
        if (!p->input_end) { flags |= TINFL_FLAG_HAS_MORE_INPUT; }
        tinfl_status status = tinfl_decompress(&p->inflate, p->input + p->input_pos, &in,
            p->dictionary, p->dictionary + p->dict_pos, &out, flags);
        p->input_pos += in;
        p->output_pos = p->dict_pos;
        p->output_end = p->dict_pos += out;
        if (status < 0) { return -EBADMSG; }
        p->done = status == TINFL_STATUS_DONE;
        if (!in && !out && !p->done && p->input_end) { return -EBADMSG; }
    }
    return p->dictionary[p->output_pos++];
}
static uint8_t eb_png_paeth(int left, int up, int diagonal)
{
    int prediction = left + up - diagonal;
    int a = prediction - left, b = prediction - up, c = prediction - diagonal;
    if (a < 0) { a = -a; } if (b < 0) { b = -b; } if (c < 0) { c = -c; }
    return a <= b && a <= c ? left : b <= c ? up : diagonal;
}
static unsigned eb_png_sample(const uint8_t *row, unsigned index, unsigned bits)
{
    if (bits == 16) { return (unsigned)row[index * 2] << 8 | row[index * 2 + 1]; }
    if (bits == 8) { return row[index]; }
    unsigned bit = index * bits;
    return (row[bit / 8] >> (8 - bits - bit % 8)) & ((1U << bits) - 1U);
}
static int eb_png_color(struct eb_album_decoder *d, struct eb_png *p, const uint8_t *row,
                        unsigned x, uint16_t *color)
{
    unsigned v[4] = {0, 0, 0, 255}, r, g, b, alpha = 255;
    unsigned max = (1U << p->depth) - 1U;
    for (unsigned i = 0; i < p->channels; ++i)
    { v[i] = eb_png_sample(row, x * p->channels + i, p->depth); }
    if (p->color == 3)
    {
        if (v[0] >= p->palette_count) { return -EBADMSG; }
        const uint8_t *entry = p->palette[v[0]];
        r = entry[0]; g = entry[1]; b = entry[2]; alpha = entry[3];
    }
    else if (p->color == 0 || p->color == 4)
    {
        r = g = b = v[0] * 255U / max;
        if (p->color == 4) { alpha = v[1] * 255U / max; }
        else if (p->have_transparent && v[0] == p->transparent[0]) { alpha = 0; }
    }
    else
    {
        r = v[0] * 255U / max; g = v[1] * 255U / max; b = v[2] * 255U / max;
        if (p->color == 6) { alpha = v[3] * 255U / max; }
        else if (p->have_transparent && v[0] == p->transparent[0] &&
                 v[1] == p->transparent[1] && v[2] == p->transparent[2]) { alpha = 0; }
    }
    if (alpha != 255)
    {
        unsigned br = ((d->background >> 11) & 31) * 255U / 31;
        unsigned bg = ((d->background >> 5) & 63) * 255U / 63;
        unsigned bb = (d->background & 31) * 255U / 31;
        r = (r * alpha + br * (255U - alpha) + 127) / 255;
        g = (g * alpha + bg * (255U - alpha) + 127) / 255;
        b = (b * alpha + bb * (255U - alpha) + 127) / 255;
    }
    *color = eb_album_rgb(r, g, b);
    return 0;
}
static int eb_png_pixels(struct eb_album_decoder *d, struct eb_png *p)
{
    static const uint8_t sx[] = {0, 4, 0, 2, 0, 1, 0}, sy[] = {0, 0, 4, 0, 2, 0, 1};
    static const uint8_t dx[] = {8, 8, 4, 4, 2, 2, 1}, dy[] = {8, 8, 8, 4, 4, 2, 2};
    unsigned passes = p->interlace ? 7 : 1;
    unsigned bpp = (p->channels * p->depth + 7U) / 8U;
    for (unsigned pass = 0; pass < passes; ++pass)
    {
        unsigned x0 = p->interlace ? sx[pass] : 0, y0 = p->interlace ? sy[pass] : 0;
        unsigned step_x = p->interlace ? dx[pass] : 1, step_y = p->interlace ? dy[pass] : 1;
        if (x0 >= d->width || y0 >= d->height) { continue; }
        unsigned width = (d->width - x0 + step_x - 1) / step_x;
        unsigned row_size = (width * p->channels * p->depth + 7U) / 8U;
        memset(p->rows, 0, sizeof(p->rows));
        unsigned which = 0;
        for (unsigned y = y0; y < d->height; y += step_y)
        {
            uint8_t *row = p->rows[which], *previous = p->rows[1U - which];
            int filter = eb_png_raw(d, p);
            if (filter < 0 || filter > 4) { return -EBADMSG; }
            for (unsigned i = 0; i < row_size; ++i)
            {
                int v = eb_png_raw(d, p);
                if (v < 0) { return v; }
                unsigned left = i >= bpp ? row[i - bpp] : 0;
                unsigned up = previous[i], diagonal = i >= bpp ? previous[i - bpp] : 0;
                unsigned predict = filter == 1 ? left : filter == 2 ? up :
                    filter == 3 ? (left + up) / 2 : filter == 4 ? eb_png_paeth(left, up, diagonal) : 0;
                row[i] = v + predict;
            }
            for (unsigned x = 0; x < width; ++x)
            {
                uint16_t color;
                int ret = eb_png_color(d, p, row, x, &color);
                if (ret) { return ret; }
                eb_album_pixel(d, d->pixels, x0 + x * step_x, y, color);
            }
            which = 1U - which;
        }
    }
    int ret = eb_png_raw(d, p);
    return ret == -ENODATA ? 0 : ret < 0 ? ret : -EBADMSG;
}
int eb_album_png(struct eb_album_decoder *d)
{
    struct eb_png *p = d->scratch;
    memset(p, 0, sizeof(*p));
    int ret = eb_png_chunk(d, p);
    uint8_t header[13];
    if (ret || memcmp(p->type, "IHDR", 4) || p->length != 13) { return -EBADMSG; }
    ret = eb_png_data(d, p, header, 13);
    if (!ret) { ret = eb_png_crc(d, p); }
    if (ret) { return ret; }
    uint32_t w = eb_png_be32(header), h = eb_png_be32(header + 4);
    if (!w || !h || w > EB_ALBUM_SOURCE_MAX || h > EB_ALBUM_SOURCE_MAX) { return -E2BIG; }
    d->width = w; d->height = h; eb_album_dimensions(d);
    p->depth = header[8]; p->color = header[9]; p->interlace = header[12];
    if (header[10] || header[11] || p->interlace > 1) { return -ENOTSUP; }
    if (p->depth != 1 && p->depth != 2 && p->depth != 4 && p->depth != 8 && p->depth != 16)
    { return -ENOTSUP; }
    switch (p->color)
    {
        case 0: p->channels = 1; break;
        case 2: p->channels = 3; break;
        case 3: p->channels = 1; if (p->depth == 16) { return -EBADMSG; } break;
        case 4: p->channels = 2; break;
        case 6: p->channels = 4; break;
        default: return -ENOTSUP;
    }
    if (p->color != 0 && p->color != 3 && p->depth < 8) { return -EBADMSG; }
    for (unsigned i = 0; i < 256; ++i) { p->palette[i][3] = 255; }
    for (;;)
    {
        ret = eb_png_chunk(d, p);
        if (ret) { return ret; }
        if (!memcmp(p->type, "IDAT", 4))
        {
            if (p->color == 3 && !p->have_palette) { return -EBADMSG; }
            p->have_idat = true;
            tinfl_init(&p->inflate);
            ret = eb_png_pixels(d, p);
            if (ret) { return ret; }
            if (p->input_pos != p->input_size || (!p->input_end && p->length)) { return -EBADMSG; }
            /* Inflate may already have requested EOF and loaded the next chunk. */
            if (!p->input_end)
            {
                ret = eb_png_input(d, p);
                if (ret) { return ret < 0 ? ret : -EBADMSG; }
            }
            break;
        }
        if (!memcmp(p->type, "PLTE", 4))
        {
            if (p->have_palette || !p->length || p->length % 3 || p->length > 768 || p->color == 0 || p->color == 4)
            { return -EBADMSG; }
            p->palette_count = p->length / 3; p->have_palette = true;
            for (unsigned i = 0; i < p->palette_count; ++i)
            {
                ret = eb_png_data(d, p, p->palette[i], 3);
                if (ret) { return ret; }
            }
            ret = eb_png_crc(d, p);
        }
        else if (!memcmp(p->type, "tRNS", 4))
        {
            if (p->have_transparent) { return -EBADMSG; }
            p->have_transparent = true;
            if (p->color == 3)
            {
                unsigned n = p->length;
                if (!p->have_palette || n > p->palette_count) { return -EBADMSG; }
                for (unsigned i = 0; i < n; ++i)
                { ret = eb_png_data(d, p, &p->palette[i][3], 1); if (ret) { return ret; } }
            }
            else
            {
                unsigned n = p->color == 0 ? 1 : p->color == 2 ? 3 : 0;
                if (!n || p->length != n * 2) { return -EBADMSG; }
                for (unsigned i = 0; i < n; ++i)
                {
                    uint8_t v[2]; ret = eb_png_data(d, p, v, 2);
                    if (ret) { return ret; }
                    p->transparent[i] = (unsigned)v[0] << 8 | v[1];
                }
            }
            ret = eb_png_crc(d, p);
        }
        else
        {
            if (!(p->type[0] & 32) || !memcmp(p->type, "acTL", 4)) { return -ENOTSUP; }
            ret = eb_png_skip(d, p);
        }
        if (ret) { return ret; }
    }
    while (memcmp(p->type, "IEND", 4))
    {
        if (!(p->type[0] & 32) || !memcmp(p->type, "acTL", 4)) { return -ENOTSUP; }
        ret = eb_png_skip(d, p);
        if (!ret) { ret = eb_png_chunk(d, p); }
        if (ret) { return ret; }
    }
    if (p->length) { return -EBADMSG; }
    ret = eb_png_crc(d, p);
    return ret ? ret : d->pos == d->io.size ? 0 : -EBADMSG;
}
