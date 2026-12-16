#ifndef AUDIO_RECORDER_RING_H
#define AUDIO_RECORDER_RING_H
#include <errno.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

/* Caller serializes metadata. A peek stays immutable until consume(), even
 * while the producer appends elsewhere. Consume only after Flash verification. */
struct audio_recorder_ring {
    uint8_t *data;
    size_t capacity;
    uint32_t produced, consumed;
};
static inline int audio_recorder_ring_push(struct audio_recorder_ring *r,
                                           const void *data, size_t size)
{
    if (!r->capacity || !data || !size || r->produced - r->consumed > r->capacity ||
        size > r->capacity - (r->produced - r->consumed))
        return -ENOBUFS;
    size_t offset = r->produced % r->capacity;
    size_t first = size < r->capacity - offset ? size : r->capacity - offset;
    memcpy(r->data + offset, data, first);
    memcpy(r->data, (const uint8_t *)data + first, size - first);
    r->produced += size;
    return 0;
}
static inline size_t audio_recorder_ring_peek(const struct audio_recorder_ring *r,
                                             const uint8_t **data)
{
    size_t size = r->produced - r->consumed;
    size_t offset = r->consumed % r->capacity;
    if (size > r->capacity - offset) size = r->capacity - offset;
    if (size > 512U) size = 512U;
    *data = r->data + offset;
    return size;
}
static inline void audio_recorder_ring_consume(struct audio_recorder_ring *r, size_t size)
{
    r->consumed += size;
}

/* Producer may briefly wait for a verified consumer release. Never hold the
 * ring lock across the wait, and use one absolute deadline for all wakeups. */
struct audio_recorder_ring_wait_io {
    void *context;
    void (*lock)(void *);
    void (*unlock)(void *);
    uint64_t (*now_ms)(void *);
    int (*error)(void *);
    int (*wait_space)(void *, uint32_t remaining_ms);
};
static inline int audio_recorder_ring_push_wait(struct audio_recorder_ring *r, const void *data,
                                                size_t size, const struct audio_recorder_ring_wait_io *io,
                                                uint32_t timeout_ms)
{
    if (!r || !data || !size || size > r->capacity || !io || !io->lock || !io->unlock ||
        !io->now_ms || !io->error || !io->wait_space) return -EINVAL;
    uint64_t deadline = io->now_ms(io->context) + timeout_ms;
    for (;;) {
        int ret = io->error(io->context);
        if (ret) return ret;
        io->lock(io->context);
        ret = audio_recorder_ring_push(r, data, size);
        io->unlock(io->context);
        if (ret != -ENOBUFS) return ret;
        uint64_t now = io->now_ms(io->context);
        if (now >= deadline) return -ENOBUFS;
        ret = io->wait_space(io->context, (uint32_t)(deadline - now));
        if (ret && ret != -EAGAIN && ret != -ETIMEDOUT) return ret;
    }
}
#endif
