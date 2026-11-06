/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <errno.h>
#include <inttypes.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/byteorder.h>
#include "mp3_config.h"
#include "stream.h"
#include "frame.h"
#include "synth.h"
#undef malloc
#undef calloc
#undef free
#include "mp3_decoder.h"

LOG_MODULE_REGISTER(mp3_decoder, LOG_LEVEL_INF);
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
    uint64_t read_us, decode_us;
    uint32_t max_read_us, max_decode_us;
    uint8_t input[INPUT_BYTES + MAD_BUFFER_GUARD];
    uint8_t pcm[1152 * 2];
};
static struct mp3_decoder instance;

static int read_at(struct mp3_decoder *d, uint32_t offset, void *data, size_t n)
{
    uint32_t t = k_cycle_get_32();
    int ret = d->read(d->context, offset, data, n);
    uint32_t us = k_cyc_to_us_floor32(k_cycle_get_32() - t);
    d->read_us += us;
    d->max_read_us = MAX(d->max_read_us, us);
    return ret;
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
    LOG_INF("[MP3] Audio byte range: %u..%u (tags excluded)", d->offset, d->end);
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
    struct mp3_decoder *d = &instance;
    if (d->active) return -EBUSY;
    memset(d, 0, sizeof(*d));
    d->active = true;
    d->read = read;
    d->context = context;
    d->end = bytes;
    mad_stream_init(&d->stream);
    mad_frame_init(&d->frame);
    mad_synth_init(&d->synth);
    int ret = skip_tags(d);
    if (!ret) ret = refill(d);
    if (ret) { mp3_decoder_close(d); return ret; }
    LOG_INF("[MP3] libmad C fixed-point; static context=%u, dedicated heap=16384 bytes",
            (unsigned int)sizeof(*d));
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
        uint32_t t = k_cycle_get_32();
        if (mad_frame_decode(&d->frame, &d->stream)) {
            if (d->stream.error == MAD_ERROR_BUFLEN) {
                if (d->offset == d->end) {
                    /* A partial final frame is an error, not successful EOF. */
                    return d->frames && d->stream.next_frame >= d->input + d->valid
                           ? 0 : -EBADMSG;
                }
                int ret = refill(d);
                if (ret) return ret;
                continue;
            }
            if (!MAD_RECOVERABLE(d->stream.error)) {
                LOG_ERR("[MP3] Decode failed: 0x%x (%s)", d->stream.error,
                        mad_stream_errorstr(&d->stream));
                return d->stream.error == MAD_ERROR_NOMEM ? -ENOMEM : -EBADMSG;
            }
            ++d->errors;
            if (++d->consecutive > ERROR_LIMIT || d->stream.next_frame <= before) {
                LOG_ERR("[MP3] Cannot recover: 0x%x (%s)", d->stream.error,
                        mad_stream_errorstr(&d->stream));
                return -EBADMSG;
            }
            continue;
        }
        if (d->frame.header.layer != MAD_LAYER_III ||
            d->frame.header.samplerate != 16000 ||
            d->frame.header.mode != MAD_MODE_SINGLE_CHANNEL) {
            LOG_ERR("[MP3] Requires Layer III, 16000 Hz mono; got layer=%u rate=%u mode=%u",
                    d->frame.header.layer, d->frame.header.samplerate, d->frame.header.mode);
            return -ENOTSUP;
        }
        mad_synth_frame(&d->synth, &d->frame);
        size_t n = d->synth.pcm.length;
        if (d->synth.pcm.channels != 1 || d->synth.pcm.samplerate != 16000 ||
            !n || n > 1152) return -EBADMSG;
        for (size_t i = 0; i < n; ++i) {
            /* Wider temporary makes rounding safe even for saturated input. */
            int64_t s = (int64_t)d->synth.pcm.samples[0][i] + (1 << (MAD_F_FRACBITS - 16));
            s = CLAMP(s, -(int64_t)MAD_F_ONE, (int64_t)MAD_F_ONE - 1);
            sys_put_le16((uint16_t)(s >> (MAD_F_FRACBITS + 1 - 16)), d->pcm + i * 2);
        }
        uint32_t us = k_cyc_to_us_floor32(k_cycle_get_32() - t);
        d->decode_us += us;
        d->max_decode_us = MAX(d->max_decode_us, us);
        d->consecutive = 0;
        ++d->frames;
        if (d->frames == 1)
            LOG_INF("[MP3] First frame: 16000 Hz mono, %u samples, bitrate=%u",
                    (unsigned int)n, (unsigned int)d->frame.header.bitrate);
        *pcm = d->pcm;
        *samples = n;
        return 1;
    }
}

void mp3_decoder_report(struct mp3_decoder *d)
{
    if (d != &instance || !d->active) return;
    LOG_INF("[MP3] Frames=%u recoverable_errors=%u; decode avg/max=%u/%u us",
            d->frames, d->errors, d->frames ? (uint32_t)(d->decode_us / d->frames) : 0,
            d->max_decode_us);
    LOG_INF("[MP3] Flash read total/max=%" PRIu64 "/%u us; heap requested current/peak=%u/%u bytes",
            d->read_us, d->max_read_us, (unsigned int)opensdk_mad_heap_used(),
            (unsigned int)opensdk_mad_heap_peak());
    size_t unused;
    if (!k_thread_stack_space_get(k_current_get(), &unused))
        LOG_INF("[MP3] Playback thread stack unused=%u bytes", (unsigned int)unused);
}

void mp3_decoder_close(struct mp3_decoder *d)
{
    if (d != &instance || !d->active) return;
    mad_frame_finish(&d->frame);
    mad_stream_finish(&d->stream);
    d->active = false;
}
