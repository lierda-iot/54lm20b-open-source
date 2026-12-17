/* SPDX-License-Identifier: Apache-2.0 */
#include "e_badge_mp3_memory.h"
#include <zephyr/kernel.h>
#include <errno.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

/* Preserve the allocator ABI declared by the unmodified vendor mp3_config.h.
 * Calls are serialized by the music worker under the audio-workspace lease. */
static struct k_heap e_badge_mp3_heap;
static size_t e_badge_mp3_used, e_badge_mp3_peak;
static bool e_badge_mp3_bound;
union e_badge_mp3_allocation
{
    size_t bytes;
    max_align_t alignment;
};

int music_player_decoder_heap_bind(void *buffer, size_t bytes)
{
    if (e_badge_mp3_used)
        return -EBUSY;
    if (!buffer || bytes < 16384U || ((uintptr_t)buffer % _Alignof(max_align_t)))
        return -EINVAL;
    k_heap_init(&e_badge_mp3_heap, buffer, bytes);
    e_badge_mp3_peak = 0;
    e_badge_mp3_bound = true;
    return 0;
}

void *__wrap_opensdk_mad_malloc(size_t bytes)
{
    if (!e_badge_mp3_bound || bytes > SIZE_MAX - sizeof(union e_badge_mp3_allocation))
        return NULL;
    union e_badge_mp3_allocation *block = k_heap_alloc(&e_badge_mp3_heap, sizeof(*block) + bytes, K_NO_WAIT);
    if (!block)
        return NULL;
    block->bytes = bytes;
    e_badge_mp3_used += bytes;
    if (e_badge_mp3_used > e_badge_mp3_peak)
        e_badge_mp3_peak = e_badge_mp3_used;
    return block + 1;
}
void __wrap_opensdk_mad_free(void *ptr)
{
    if (!ptr)
        return;
    union e_badge_mp3_allocation *block = (union e_badge_mp3_allocation *)ptr - 1;
    e_badge_mp3_used -= block->bytes;
    k_heap_free(&e_badge_mp3_heap, block);
}
void *__wrap_opensdk_mad_calloc(size_t count, size_t bytes)
{
    if (bytes && count > SIZE_MAX / bytes)
        return NULL;
    size_t total = count * bytes;
    void *ptr = __wrap_opensdk_mad_malloc(total);
    if (ptr)
        memset(ptr, 0, total);
    return ptr;
}
size_t __wrap_opensdk_mad_heap_used(void)
{
    return e_badge_mp3_used;
}
size_t __wrap_opensdk_mad_heap_peak(void)
{
    return e_badge_mp3_peak;
}
