#ifndef E_BADGE_ALBUM_CODEC_PRIV_H
#define E_BADGE_ALBUM_CODEC_PRIV_H
#include "e_badge_album_codec.h"
#include <errno.h>
#include <string.h>
#define EB_DELTA_CACHE_BYTES (8U * 1024U)
struct eb_gif_frame
{
    uint16_t x, y, width, height, delay;
    uint8_t disposal, transparent, transparent_index, interlaced;
};
struct eb_album_decoder
{
    struct eb_album_io io;
    uint16_t width, height, out_width, out_height, background;
    uint8_t format;
    int error;
    uint32_t pos, cache_offset, cache_size, index;
    uint32_t cache_capacity, stream_crc;
    uint8_t *cache;
    uint8_t small_cache[512];
    uint16_t *pixels;
    void *scratch;
    struct eb_album_rect dirty[EB_DELTA_BLOCKS];
    struct
    {
        uint16_t *prefix;
        uint16_t colors[256];
        uint8_t *suffix;
        uint8_t stack[4096], global[768], local[768];
        uint16_t global_count, local_count, background_color;
        uint8_t background_index;
        struct eb_gif_frame last;
    } gif;
    uint32_t start, frames, repeat, loops;
};
int eb_album_delta_init(struct eb_album_decoder *);
int eb_album_delta_next(struct eb_album_decoder *, struct eb_album_frame *);
uint16_t eb_album_le16(const uint8_t *);
int eb_album_read(struct eb_album_decoder *, void *, size_t);
int eb_album_byte(struct eb_album_decoder *);
int eb_album_seek(struct eb_album_decoder *, uint32_t);
void eb_album_dimensions(struct eb_album_decoder *);
void eb_album_fill(struct eb_album_decoder *, uint16_t *, uint16_t);
void eb_album_pixel(struct eb_album_decoder *, uint16_t *, unsigned, unsigned, uint16_t);
void eb_album_canvas_pixel(uint16_t *, unsigned width, unsigned height, unsigned x, unsigned y, uint16_t);
struct eb_album_span { uint16_t *pixels; unsigned first, end; };
void eb_album_canvas_span(uint16_t *, unsigned width, unsigned height, unsigned x, unsigned y,
                           unsigned length, struct eb_album_span *);
uint16_t eb_album_rgb(unsigned r, unsigned g, unsigned b);
int eb_album_png(struct eb_album_decoder *);
#endif
