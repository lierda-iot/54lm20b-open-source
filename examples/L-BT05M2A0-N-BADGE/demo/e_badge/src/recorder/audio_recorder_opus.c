/* SPDX-License-Identifier: Apache-2.0 */
#include "audio_recorder_opus.h"
#include "opus.h"
#include <errno.h>
#include <string.h>

/* Upstream NONTHREADSAFE_PSEUDOSTACK hooks. No vendor edits and no heap/VLA.
 * All Opus calls belong to the recorder worker or its joined Flash consumer.
 */
extern char *global_stack;
extern char *scratch_ptr;
#define GUARD_BYTES 16U
#define DESCRIPTOR_BYTES 16U

static unsigned get16(const uint8_t *p) { return p[0] | ((unsigned)p[1] << 8); }
static uint32_t get32(const uint8_t *p) { return get16(p) | ((uint32_t)get16(p + 2) << 16); }
static void put16(uint8_t *p, unsigned v) { p[0] = v; p[1] = v >> 8; }
static void put32(uint8_t *p, uint32_t v) { put16(p, v); put16(p + 2, v >> 16); }

size_t audio_recorder_opus_workspace_bytes(void)
{
    size_t state = (size_t)opus_encoder_get_size(1);
    if (state < (size_t)opus_decoder_get_size(1)) state = (size_t)opus_decoder_get_size(1);
    return ((state + 15U) & ~(size_t)15U) + GUARD_BYTES * 2U + AUDIO_RECORDER_OPUS_SCRATCH_BYTES;
}

uint32_t audio_recorder_opus_capture_budget(uint32_t capacity, unsigned delay)
{
    if (capacity < 16U) return 0;
    uint32_t frames = (capacity - 16U) / AUDIO_RECORDER_OPUS_PACKET_BYTES;
    uint32_t drain = (delay + AUDIO_RECORDER_OPUS_FRAME_SAMPLES - 1U) / AUDIO_RECORDER_OPUS_FRAME_SAMPLES;
    if (frames <= drain) return 0;
    frames -= drain;
    uint32_t maximum = AUDIO_RECORDER_PCM_BYTES / AUDIO_RECORDER_OPUS_FRAME_BYTES;
    return (frames < maximum ? frames : maximum) * AUDIO_RECORDER_OPUS_FRAME_BYTES;
}

static int check_scratch(struct audio_recorder_opus *c)
{
    for (unsigned i = 0; i < GUARD_BYTES; ++i) {
        if (c->scratch[(ptrdiff_t)i - (ptrdiff_t)GUARD_BYTES] != 0xa5 ||
            c->scratch[AUDIO_RECORDER_OPUS_SCRATCH_BYTES + i] != 0xa5) {
            c->failed = true;
            return -EFAULT;
        }
    }
    if (global_stack != (char *)c->scratch) {
        c->failed = true;
        return -EFAULT;
    }
    return 0;
}

int audio_recorder_opus_start(struct audio_recorder_opus *c, void *workspace, size_t bytes, bool record)
{
    size_t needed = audio_recorder_opus_workspace_bytes();
    if (!c || !workspace || (uintptr_t)workspace % 16U || bytes < needed) return -ENOMEM;
    memset(c, 0, sizeof(*c));
    c->state = workspace;
    c->scratch = (uint8_t *)workspace + needed - AUDIO_RECORDER_OPUS_SCRATCH_BYTES - GUARD_BYTES;
    c->record = record;
    memset(c->scratch - GUARD_BYTES, 0xa5, GUARD_BYTES);
    memset(c->scratch + AUDIO_RECORDER_OPUS_SCRATCH_BYTES, 0xa5, GUARD_BYTES);
    scratch_ptr = global_stack = (char *)c->scratch;
    int ret = record ? opus_encoder_init(c->state, AUDIO_RECORDER_RATE, 1, OPUS_APPLICATION_VOIP) :
                       opus_decoder_init(c->state, AUDIO_RECORDER_RATE, 1);
    if (ret != OPUS_OK) return -EIO;
    if (record) {
        if (opus_encoder_ctl(c->state, OPUS_SET_BITRATE(AUDIO_RECORDER_OPUS_BITRATE)) != OPUS_OK ||
            opus_encoder_ctl(c->state, OPUS_SET_VBR(0)) != OPUS_OK ||
            opus_encoder_ctl(c->state, OPUS_SET_COMPLEXITY(AUDIO_RECORDER_OPUS_COMPLEXITY)) != OPUS_OK ||
            opus_encoder_ctl(c->state, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE)) != OPUS_OK ||
            opus_encoder_ctl(c->state, OPUS_SET_DTX(0)) != OPUS_OK ||
            opus_encoder_ctl(c->state, OPUS_SET_INBAND_FEC(0)) != OPUS_OK) return -EIO;
        int delay;
        if (opus_encoder_ctl(c->state, OPUS_GET_LOOKAHEAD(&delay)) != OPUS_OK || delay < 0 ||
            delay > (int)AUDIO_RECORDER_RATE) return -EIO;
        c->lookahead = (uint16_t)delay;
    }
    return check_scratch(c);
}

static int write_descriptor(struct audio_recorder_opus *c, struct audio_recorder_store *store)
{
    if (c->header_written) return 0;
    uint8_t h[DESCRIPTOR_BYTES] = {'O', 'P', 'U', '1'};
    put16(h + 4, AUDIO_RECORDER_RATE);
    h[6] = 1; h[7] = 20;
    put16(h + 8, c->lookahead);
    put16(h + 10, AUDIO_RECORDER_OPUS_BITRATE / 1000U);
    put32(h + 12, audio_recorder_crc32(0, h, 12));
    int ret = audio_recorder_store_append(store, h, sizeof(h));
    if (!ret) c->header_written = true;
    return ret;
}

static int save_pending(struct audio_recorder_opus *c, struct audio_recorder_store *store)
{
    if (!c->pending_bytes) return 0;
    if (store->stream_length < c->pending_offset ||
        store->stream_length > c->pending_offset + c->pending_bytes) return -EBADMSG;
    size_t saved = store->stream_length - c->pending_offset;
    int ret = saved == c->pending_bytes ? 0 :
        audio_recorder_store_append(store, c->packet + saved, c->pending_bytes - saved);
    if (!ret) {
        c->input_samples += c->pending_samples;
        c->pending_bytes = c->pending_samples = 0;
    }
    return ret;
}

static int make_packet(struct audio_recorder_opus *c, const void *pcm, size_t bytes)
{
    const uint8_t *p = pcm;
    memset(c->pcm, 0, sizeof(c->pcm));
    for (size_t i = 0; i < bytes / 2U; ++i) c->pcm[i] = (int16_t)get16(p + i * 2U);
    uint64_t begin = c->clock_us ? c->clock_us() : 0;
    int ret = opus_encode(c->state, c->pcm, AUDIO_RECORDER_OPUS_FRAME_SAMPLES,
                      c->packet + 8, AUDIO_RECORDER_OPUS_PACKET_MAX);
    if (c->clock_us) {
        uint64_t elapsed = c->clock_us() - begin;
        c->encode_us_total += elapsed;
        if (elapsed > c->encode_us_max) c->encode_us_max = (uint32_t)elapsed;
    }
    ++c->encode_calls;
    int checked = check_scratch(c);
    if (checked) return checked;
    if (ret != (int)AUDIO_RECORDER_OPUS_PACKET_BYTES - 8) { c->failed = true; return -EILSEQ; }
    c->coded_samples += AUDIO_RECORDER_OPUS_FRAME_SAMPLES;
    c->pending_samples = (uint16_t)(bytes / 2U);
    c->pending_bytes = (uint16_t)(8U + ret);
    put16(c->packet, (unsigned)ret);
    put16(c->packet + 2, c->pending_samples);
    uint32_t crc = audio_recorder_crc32(0, c->packet, 4);
    put32(c->packet + 4, audio_recorder_crc32(crc, c->packet + 8, (size_t)ret));
    return 0;
}

int audio_recorder_opus_append(struct audio_recorder_opus *c, struct audio_recorder_store *store,
                               const void *pcm, size_t bytes)
{
    if (!c || !c->record || c->failed || !pcm || !bytes || bytes % 2U ||
        bytes > AUDIO_RECORDER_OPUS_FRAME_BYTES) return -EINVAL;
    if (c->pending_bytes) {
        if (c->pending_samples != bytes / 2U) return -EINVAL;
        return save_pending(c, store);
    }
    int ret = write_descriptor(c, store);
    if (ret) return ret;
    c->pending_offset = store->stream_length;
    ret = make_packet(c, pcm, bytes);
    return ret ? ret : save_pending(c, store);
}

int audio_recorder_opus_finish(struct audio_recorder_opus *c, struct audio_recorder_store *store)
{
    if (!c || !c->record || c->failed || !c->input_samples) return -EINVAL;
    if (c->pending_bytes) {
        if (c->pending_samples) return -EINVAL;
        int ret = save_pending(c, store);
        if (ret) return ret;
    }
    while (c->coded_samples < c->input_samples + c->lookahead) {
        c->pending_offset = store->stream_length;
        int ret = make_packet(c, NULL, 0);
        if (!ret) ret = save_pending(c, store);
        if (ret) return ret;
    }
    return 0;
}

static int descriptor(struct audio_recorder_reader *r, uint16_t *delay)
{
    uint8_t h[DESCRIPTOR_BYTES];
    int ret = audio_recorder_reader_read(r, 0, h, sizeof(h));
    if (ret) return ret;
    if (memcmp(h, "OPU1", 4) || get16(h + 4) != AUDIO_RECORDER_RATE || h[6] != 1 || h[7] != 20 ||
        get16(h + 8) > AUDIO_RECORDER_RATE || get16(h + 10) != AUDIO_RECORDER_OPUS_BITRATE / 1000U ||
        get32(h + 12) != audio_recorder_crc32(0, h, 12)) return -EBADMSG;
    *delay = (uint16_t)get16(h + 8);
    return 0;
}

static int read_packet(struct audio_recorder_reader *r, uint32_t offset, uint8_t *p, unsigned *length,
                        unsigned *samples)
{
    if (offset > r->entry.length || r->entry.length - offset < 8U) return -EBADMSG;
    int ret = audio_recorder_reader_read(r, offset, p, 8);
    if (ret) return ret;
    *length = get16(p); *samples = get16(p + 2);
    if (!*length || *length > AUDIO_RECORDER_OPUS_PACKET_MAX || *samples > AUDIO_RECORDER_OPUS_FRAME_SAMPLES ||
        *length > r->entry.length - offset - 8U) return -EBADMSG;
    ret = audio_recorder_reader_read(r, offset + 8U, p + 8, *length);
    if (ret) return ret;
    uint32_t crc = audio_recorder_crc32(0, p, 4);
    return get32(p + 4) == audio_recorder_crc32(crc, p + 8, *length) ? 0 : -EBADMSG;
}

int audio_recorder_opus_validate(struct audio_recorder_reader *r, bool (*cancelled)(void *), void *context)
{
    uint16_t delay;
    int ret = descriptor(r, &delay);
    if (ret) return ret;
    uint32_t offset = DESCRIPTOR_BYTES, input = 0, coded = 0;
    bool tail = false;
    uint8_t packet[8U + AUDIO_RECORDER_OPUS_PACKET_MAX];
    while (offset < r->entry.length) {
        if (cancelled && cancelled(context)) return -ECANCELED;
        unsigned length, samples;
        ret = read_packet(r, offset, packet, &length, &samples);
        if (ret) return ret;
        if ((tail && samples) || opus_packet_get_nb_samples(packet + 8, (opus_int32)length,
                                  AUDIO_RECORDER_RATE) != AUDIO_RECORDER_OPUS_FRAME_SAMPLES) return -EBADMSG;
        tail = samples < AUDIO_RECORDER_OPUS_FRAME_SAMPLES;
        input += samples; coded += AUDIO_RECORDER_OPUS_FRAME_SAMPLES;
        offset += 8U + length;
        if (r->store->io.yield) r->store->io.yield(r->store->io.context);
    }
    return input * 2U == r->entry.pcm_bytes && coded >= input + delay &&
        coded - input - delay < AUDIO_RECORDER_OPUS_FRAME_SAMPLES ? 0 : -EBADMSG;
}

int audio_recorder_opus_open(struct audio_recorder_opus *c, struct audio_recorder_reader *r)
{
    if (!c || c->record || c->failed) return -EINVAL;
    int ret = descriptor(r, &c->lookahead);
    if (ret) return ret;
    c->skip = c->lookahead;
    c->read_offset = DESCRIPTOR_BYTES;
    return 0;
}

int audio_recorder_opus_read(struct audio_recorder_opus *c, struct audio_recorder_reader *r,
                             uint32_t offset, void *data, size_t bytes)
{
    if (!c || c->record || c->failed || !data || !bytes || bytes % 2U || offset != c->output_bytes ||
        offset > r->entry.pcm_bytes || bytes > r->entry.pcm_bytes - offset) return -EINVAL;
    uint8_t *out = data;
    for (size_t done = 0; done < bytes;) {
        if (c->pcm_position == c->pcm_count) {
            unsigned length, samples;
            int ret = read_packet(r, c->read_offset, c->packet, &length, &samples);
            if (ret) return ret;
            ret = opus_decode(c->state, c->packet + 8, (opus_int32)length, c->pcm,
                              AUDIO_RECORDER_OPUS_FRAME_SAMPLES, 0);
            int checked = check_scratch(c);
            if (checked) return checked;
            if (ret != (int)AUDIO_RECORDER_OPUS_FRAME_SAMPLES) return -EBADMSG;
            c->read_offset += 8U + length;
            c->pcm_count = (uint16_t)ret;
            c->pcm_position = c->skip < (uint32_t)ret ? (uint16_t)c->skip : (uint16_t)ret;
            c->skip -= c->pcm_position;
            continue;
        }
        put16(out + done, (uint16_t)c->pcm[c->pcm_position++]);
        done += 2U;
    }
    c->output_bytes += (uint32_t)bytes;
    return 0;
}
