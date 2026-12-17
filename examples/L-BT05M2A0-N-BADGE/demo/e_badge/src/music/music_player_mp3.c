/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <errno.h>
#include <inttypes.h>
#include <string.h>
#include <stdbool.h>
#define MIN(a,b) ((a)<(b)?(a):(b))
#define BIT(n) (1U << (n))
#define CLAMP(x,a,b) ((x)<(a)?(a):((x)>(b)?(b):(x)))


#include "mp3_config.h"
#include "stream.h"
#include "frame.h"
#include "synth.h"
#undef malloc
#undef calloc
#undef free
#include "music_player_mp3.h"


#define INPUT_BYTES 4096U
#define ERROR_LIMIT 16U
struct mp3_decoder {
    struct mad_stream stream;
    struct mad_frame frame;
    struct mad_synth synth;
    mp3_read_fn read;
    void *context;
    uint32_t offset, end;
    size_t valid;
    bool active;
    uint32_t frames, errors, consecutive;
    uint8_t input[INPUT_BYTES + MAD_BUFFER_GUARD];
    uint8_t pcm[1152 * 2];
};
#ifdef MUSIC_PLAYER_EXTERNAL_DECODER
#include "e_badge_mp3_memory.h"
static struct mp3_decoder *instance_ptr;
#define instance (*instance_ptr)
static bool decoder_active;
int mp3_decoder_bind_workspace(void *buffer, size_t bytes)
{
    size_t head = (sizeof(struct mp3_decoder) + 7U) & ~7U;
    if (decoder_active) return -EBUSY;
    if (!buffer || (uintptr_t)buffer % 8U || bytes < head + 16384U) return -EINVAL;
    int ret = music_player_decoder_heap_bind((uint8_t *)buffer + head, bytes - head);
    if (!ret) { instance_ptr = buffer; memset(instance_ptr, 0, sizeof(*instance_ptr)); }
    return ret;
}
#else
static struct mp3_decoder instance;
#endif
static uint32_t sys_get_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static void sys_put_le16(uint16_t n, uint8_t *p) { p[0] = n; p[1] = n >> 8; }


static int read_at(struct mp3_decoder *d, uint32_t offset, void *data, size_t n)
{
    return d->read(d->context, offset, data, n);
}

/* Skip bounded ID3v2 headers without allocating tag-sized RAM. Strip known
 * terminal tags so their bytes cannot be mistaken for broken audio frames.
 */
static int skip_tags(struct mp3_decoder *d)
{
    uint8_t h[32];
    for (unsigned int tags = 0; tags < 8 && d->end - d->offset >= 10; ++tags) {
        int ret = read_at(d, d->offset, h, 10);
        if (ret) return ret;
        if (memcmp(h, "ID3", 3)) break;
        if (h[3] < 2 || h[3] > 4 || h[4] == 0xff ||
            ((h[6] | h[7] | h[8] | h[9]) & 0x80)) return -EBADMSG;
        uint32_t n = ((uint32_t)h[6] << 21) | ((uint32_t)h[7] << 14) |
                     ((uint32_t)h[8] << 7) | h[9];
        n += 10 + ((h[3] == 4 && (h[5] & 0x10)) ? 10 : 0);
        if (n > d->end - d->offset) return -EBADMSG;
        d->offset += n;
    }
    if (d->end - d->offset >= 128) {
        int ret = read_at(d, d->end - 128, h, 3);
        if (ret) return ret;
        if (!memcmp(h, "TAG", 3)) d->end -= 128;
    }
    if (d->end - d->offset >= 32) {
        int ret = read_at(d, d->end - 32, h, 32);
        if (ret) return ret;
        if (!memcmp(h, "APETAGEX", 8)) {
            uint32_t n = sys_get_le32(h + 12);
            if (n < 32 || n > d->end - d->offset) return -EBADMSG;
            d->end -= n;
            if (sys_get_le32(h + 20) & BIT(31)) {
                if (d->end - d->offset < 32) return -EBADMSG;
                d->end -= 32; /* optional APE header, not included in tag size */
            }
        }
    }
    return d->offset < d->end ? 0 : -EBADMSG;
}

static int refill(struct mp3_decoder *d)
{
    size_t keep = 0;
    if (d->stream.next_frame) {
        if (d->stream.next_frame < d->input ||
            d->stream.next_frame > d->input + d->valid) return -EBADMSG;
        keep = d->input + d->valid - d->stream.next_frame;
        memmove(d->input, d->stream.next_frame, keep);
    }
    if (keep >= INPUT_BYTES) return -EBADMSG; /* oversized frame / no progress */
    size_t n = MIN(INPUT_BYTES - keep, d->end - d->offset);
    if (n) {
        int ret = read_at(d, d->offset, d->input + keep, n);
        if (ret) return ret;
        d->offset += n;
    }
    d->valid = keep + n;
    size_t buffered = d->valid;
    if (d->offset == d->end) {
        memset(d->input + buffered, 0, MAD_BUFFER_GUARD);
        buffered += MAD_BUFFER_GUARD;
    }
    mad_stream_buffer(&d->stream, d->input, buffered);
    return 0;
}

int mp3_decoder_open(struct mp3_decoder **out, mp3_read_fn read, void *context, uint32_t bytes)
{
    if (!out || !read || !bytes) return -EINVAL;
    *out = NULL;
#ifdef MUSIC_PLAYER_EXTERNAL_DECODER
    if (!instance_ptr) return -ENODEV;
#endif
    struct mp3_decoder *d = &instance;
    if (d->active) return -EBUSY;
    memset(d, 0, sizeof(*d));
    d->active = true;
#ifdef MUSIC_PLAYER_EXTERNAL_DECODER
    decoder_active = true;
#endif
    d->read = read;
    d->context = context;
    d->end = bytes;
    mad_stream_init(&d->stream);
    mad_frame_init(&d->frame);
    mad_synth_init(&d->synth);
    int ret = skip_tags(d);
    if (!ret) ret = refill(d);
    if (ret) { mp3_decoder_close(d); return ret; }
    *out = d;
    return 0;
}

int mp3_decoder_next(struct mp3_decoder *d, const uint8_t **pcm, size_t *samples)
{
    if (d != &instance || !d->active || !pcm || !samples) return -EINVAL;
    for (;;) {
        const uint8_t *before = d->stream.next_frame;
        if (d->offset == d->end && before && before >= d->input + d->valid)
            return d->frames ? 0 : -EBADMSG;
        if (mad_frame_decode(&d->frame, &d->stream)) {
            if (d->stream.error == MAD_ERROR_BUFLEN) {
                if (d->offset == d->end) {
                    /* A partial final frame is an error, not successful EOF. */
                    return d->frames && d->stream.next_frame && d->stream.next_frame >= d->input + d->valid
                           ? 0 : -EBADMSG;
                }
                int ret = refill(d);
                if (ret) return ret;
                continue;
            }
            if (!MAD_RECOVERABLE(d->stream.error)) {
                return d->stream.error == MAD_ERROR_NOMEM ? -ENOMEM : -EBADMSG;
            }
            ++d->errors;
            if (++d->consecutive > ERROR_LIMIT || (before && d->stream.next_frame <= before)) {
                return -EBADMSG;
            }
            continue;
        }
        if (d->frame.header.layer != MAD_LAYER_III ||
            d->frame.header.samplerate != 8000 ||
            d->frame.header.mode != MAD_MODE_SINGLE_CHANNEL) {
            return -ENOTSUP;
        }
        mad_synth_frame(&d->synth, &d->frame);
        size_t n = d->synth.pcm.length;
        if (d->synth.pcm.channels != 1 || d->synth.pcm.samplerate != 8000 ||
            !n || n > 1152) return -EBADMSG;
        for (size_t i = 0; i < n; ++i) {
            /* Wider temporary makes rounding safe even for saturated input. */
            int64_t s = (int64_t)d->synth.pcm.samples[0][i] + (1 << (MAD_F_FRACBITS - 16));
            s = CLAMP(s, -(int64_t)MAD_F_ONE, (int64_t)MAD_F_ONE - 1);
            sys_put_le16((uint16_t)(s >> (MAD_F_FRACBITS + 1 - 16)), d->pcm + i * 2);
        }
        d->consecutive = 0;
        ++d->frames;
        *pcm = d->pcm;
        *samples = n;
        return 1;
    }
}

void mp3_decoder_close(struct mp3_decoder *d)
{
    if (d != &instance || !d->active) return;
    mad_frame_finish(&d->frame);
    mad_stream_finish(&d->stream);
    d->active = false;
#ifdef MUSIC_PLAYER_EXTERNAL_DECODER
    decoder_active = false;
#endif
}

int music_player_mp3_probe(mp3_read_fn read, void *context, uint32_t bytes, uint32_t *samples)
{
    if (!read || !bytes || !samples) return -EINVAL;
    /* Only range fields of this small object are needed by skip_tags. */
#ifdef MUSIC_PLAYER_EXTERNAL_DECODER
    if (!instance_ptr) return -ENODEV;
#endif
    struct mp3_decoder *d = &instance;
    if (d->active) return -EBUSY;
    memset(d, 0, sizeof(*d));
    d->read = read;
    d->context = context;
    d->end = bytes;
    int ret = skip_tags(d);
    if (ret) return ret;
    uint32_t pos = d->offset, total = 0, cached = 0, start = 0;
    static const uint16_t rates[] = {0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,0};
    while (pos < d->end) {
        if (d->end - pos < 4) return -EBADMSG;
        if (!cached || pos < start || pos + 4 > start + cached) {
            start = pos;
            cached = MIN(INPUT_BYTES, d->end - pos);
            ret = read(context, pos, d->input, cached);
            if (ret) return ret;
        }
        const uint8_t *h = d->input + pos - start;
        /* MPEG 2.5, Layer III, 8 kHz, mono. Reject free/reserved rates. */
        if (h[0] != 0xff || (h[1] & 0xfe) != 0xe2 ||
            (h[2] & 0x0c) != 8 || (h[3] & 0xc0) != 0xc0) return -ENOTSUP;
        uint32_t bitrate = rates[h[2] >> 4];
        uint32_t size = 72000U * bitrate / 8000U + ((h[2] >> 1) & 1U);
        if (!bitrate || size < 4 || size > d->end - pos || total > 8000U * 3600U - 576U)
            return -EBADMSG;
        total += 576;
        pos += size;
    }
    if (!total) return -EBADMSG;
    *samples = total;
    return 0;
}
