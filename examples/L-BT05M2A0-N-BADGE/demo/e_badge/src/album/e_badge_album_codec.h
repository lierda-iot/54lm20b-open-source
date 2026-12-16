#ifndef E_BADGE_ALBUM_CODEC_H
#define E_BADGE_ALBUM_CODEC_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define EB_ALBUM_SIDE 360U
#define EB_ALBUM_SOURCE_MAX 512U
#define EB_ALBUM_GIF_MAX 360U
/* Pixel centres inside the 360-pixel circular display; rows are packed. */
#define EB_ALBUM_CANVAS_PIXELS 101780U
#define EB_ALBUM_CANVAS_BYTES (EB_ALBUM_CANVAS_PIXELS * 2U)
/* Shared between PNG inflate/scanlines and the GIF LZW dictionary. */
#define EB_ALBUM_SCRATCH_BYTES (50U * 1024U)
#define EB_ALBUM_WORK_BYTES ((EB_ALBUM_CANVAS_BYTES + EB_ALBUM_SCRATCH_BYTES + 15U) & ~15U)
#define EB_ALBUM_AUX_BYTES 8192U
#define EB_ALBUM_PNG 1U
#define EB_ALBUM_GIF 2U
struct eb_album_io
{
    void *context;
    uint32_t size;
    int (*read)(void *, uint32_t, void *, size_t);
    bool (*cancelled)(void *);
};
struct eb_album_frame
{
    const uint16_t *pixels;
    uint16_t width, height;
    uint32_t delay_ms, index;
    uint16_t background;
    bool animated;
    uint8_t format;
};
struct eb_album_decoder;
/* One packed RGB565 canvas. Retire the previous image before open; serialize
 * next with all image reads, including LVGL rendering. Corners outside the
 * physical circle are not stored; read_line fills them with background.
 * No heap/filesystem dependency. */
int eb_album_codec_open(struct eb_album_decoder **, const struct eb_album_io *,
                        void *work, size_t work_size, void *aux, size_t aux_size, uint16_t background);
int eb_album_codec_next(struct eb_album_decoder *, struct eb_album_frame *);
int eb_album_frame_read_line(const struct eb_album_frame *, unsigned x, unsigned y,
                             unsigned length, uint16_t *out);
uint32_t eb_album_crc32(uint32_t previous, const void *, size_t);
#endif
