#include "audio_recorder_session.h"

#include <errno.h>
#include <string.h>

#define AUDIO_RECORDER_I2S_BLOCK 1024U

static bool audio_recorder_session_valid(const struct audio_recorder_session_io *io)
{
    return io != NULL && io->open != NULL && io->close != NULL && io->read != NULL &&
           io->write != NULL && io->cancelled != NULL && io->sleep_ms != NULL && io->progress != NULL;
}

static int16_t audio_recorder_sample(const uint8_t *p)
{
    return (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static unsigned int audio_recorder_choose_slot(const uint8_t *block, size_t size)
{
    int64_t sum[2] = {0};
    uint64_t squares[2] = {0};
    size_t frames = size / 4U;

    for (size_t i = 0; i < frames; ++i)
    {
        for (unsigned int slot = 0; slot < 2; ++slot)
        {
            int32_t sample = audio_recorder_sample(block + i * 4U + slot * 2U);

            sum[slot] += sample;
            squares[slot] += (int64_t)sample * sample;
        }
    }
    uint64_t left = squares[0] * frames - (uint64_t)(sum[0] * sum[0]);
    uint64_t right = squares[1] * frames - (uint64_t)(sum[1] * sum[1]);

    return right > left ? 1U : 0U;
}

static int audio_recorder_capture_impl(const struct audio_recorder_session_io *io,
                           uint8_t *ram, size_t capacity, int input_slot, size_t *size)
{
    uint8_t block[AUDIO_RECORDER_I2S_BLOCK];

    if (!audio_recorder_session_valid(io) || size == NULL ||
        (ram ? capacity < AUDIO_RECORDER_PCM_BYTES : io->capture_chunk == NULL) || input_slot < -1 || input_slot > 1)
    {
        return -EINVAL;
    }
    size_t limit = io->max_pcm_bytes && io->max_pcm_bytes < AUDIO_RECORDER_PCM_BYTES ?
        io->max_pcm_bytes : AUDIO_RECORDER_PCM_BYTES;
    if (!limit || limit % 2U) return -EINVAL;
    *size = 0;
    if (io->cancelled(io->context))
    {
        return 0;
    }
    int ret = io->open(io->context, true);

    if (ret != 0)
    {
        return ret;
    }
    /* At 8 kHz one 256-frame block lasts 32 ms. */
    for (unsigned int i = 0; i < 4U && !io->cancelled(io->context); ++i)
    {
        size_t done = 0;

        ret = io->read(io->context, block, sizeof(block), &done);
        if (ret == 0 && done != sizeof(block))
        {
            ret = -EIO;
        }
        if (ret != 0)
        {
            goto close;
        }
    }
    bool slot_reported = false;
    while (*size < limit && !io->cancelled(io->context))
    {
        size_t mono_bytes = limit - *size;

        if (mono_bytes > sizeof(block) / 2U)
        {
            mono_bytes = sizeof(block) / 2U;
        }
        size_t done = 0;

        ret = io->read(io->context, block, mono_bytes * 2U, &done);
        if (ret == 0 && done != mono_bytes * 2U)
        {
            ret = -EIO;
        }
        if (ret != 0)
        {
            goto close;
        }
        if (input_slot < 0)
        {
            input_slot = (int)audio_recorder_choose_slot(block, done);
        }
        if (!slot_reported && io->capture_slot != NULL)
        {
            io->capture_slot(io->context, (unsigned int)input_slot);
            slot_reported = true;
        }
        uint8_t *mono = ram ? ram + *size : block;
        for (size_t i = 0; i < mono_bytes / 2U; ++i)
        {
            memmove(mono + i * 2U, block + i * 4U + (unsigned int)input_slot * 2U, 2);
        }
        if (io->capture_chunk != NULL)
        {
            ret = io->capture_chunk(io->context, mono, mono_bytes);
            if (ret != 0)
            {
                goto close;
            }
        }
        *size += mono_bytes; /* Count only blocks accepted by the consumer. */
        io->progress(io->context, true, (uint32_t)*size);
    }
close:
    {
        int closed = io->close(io->context);

        if (ret == 0)
        {
            ret = closed;
        }
    }
    return ret;
}

int audio_recorder_capture(const struct audio_recorder_session_io *io,
                           uint8_t *ram, size_t capacity, int slot, size_t *size)
{
    if (!ram) return -EINVAL;
    return audio_recorder_capture_impl(io, ram, capacity, slot, size);
}
int audio_recorder_capture_stream(const struct audio_recorder_session_io *io,
                                 int slot, size_t *size)
{
    return audio_recorder_capture_impl(io, NULL, 0, slot, size);
}

static int audio_recorder_send(const struct audio_recorder_session_io *io,
                               const uint8_t *stereo, size_t size)
{
    size_t done = 0;
    int ret = io->write(io->context, stereo, size, &done);

    return ret != 0 ? ret : done == size ? 0 : -EIO;
}

static int audio_recorder_playback_impl(const struct audio_recorder_session_io *io,
                            const uint8_t *ram, size_t size)
{
    uint8_t block[AUDIO_RECORDER_I2S_BLOCK];
    uint8_t mono[512];

    if (!audio_recorder_session_valid(io) || (!ram && !io->playback_read) || size == 0U ||
        size > AUDIO_RECORDER_PCM_BYTES || size % 2U != 0U)
    {
        return -EINVAL;
    }
    if (io->cancelled(io->context))
    {
        return 0;
    }
    int ret = io->open(io->context, false);

    if (ret != 0)
    {
        return ret;
    }
    io->progress(io->context, false, 0);
    for (size_t offset = 0; offset < size && !io->cancelled(io->context);)
    {
        size_t count = size - offset;

        if (count > sizeof(block) / 2U)
        {
            count = sizeof(block) / 2U;
        }
        const uint8_t *source = ram ? ram + offset : mono;
        if (!ram) {
            ret = io->playback_read(io->context, offset, mono, count);
            if (ret) break;
        }
        for (size_t i = 0; i < count; i += 2U)
        {
            memcpy(block + i * 2U, source + i, 2);
            memcpy(block + i * 2U + 2U, source + i, 2);
        }
        ret = audio_recorder_send(io, block, count * 2U);
        if (ret != 0)
        {
            break;
        }
        offset += count;
        io->progress(io->context, false, (uint32_t)offset);
    }
    /* stop() discards queues. The existing port has eight software blocks
     * and at most four additional pending/DMA blocks. Flush with >12 blocks
     * of silence, then allow a final bounded tail before stopping clocks.
     */
    memset(block, 0, sizeof(block));
    for (unsigned int i = 0; ret == 0 && i < 16U && !io->cancelled(io->context); ++i)
    {
        ret = audio_recorder_send(io, block, sizeof(block));
    }
    for (unsigned int i = 0; ret == 0 && i < 20U && !io->cancelled(io->context); ++i)
    {
        io->sleep_ms(io->context, 20);
    }
    int closed = io->close(io->context);

    if (ret == -ECANCELED && io->cancelled(io->context)) ret = 0;
    return ret != 0 ? ret : closed;
}

int audio_recorder_playback(const struct audio_recorder_session_io *io,
                            const uint8_t *ram, size_t size)
{
    if (!ram) return -EINVAL;
    return audio_recorder_playback_impl(io, ram, size);
}
int audio_recorder_playback_stream(const struct audio_recorder_session_io *io, size_t size)
{
    return audio_recorder_playback_impl(io, NULL, size);
}
