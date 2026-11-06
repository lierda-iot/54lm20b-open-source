/* SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <stddef.h>
#include <string.h>
/* Dedicated heap: MP3 allocations cannot consume the codec backend's heap.
 * Calls are serialized by the single synchronous playback context.
 */
K_HEAP_DEFINE(mad_heap, 16384);
union allocation {
    size_t bytes;
    max_align_t align;
};
static size_t used, peak;
void *opensdk_mad_malloc(size_t bytes)
{
    if (bytes > SIZE_MAX - sizeof(union allocation)) return NULL;
    union allocation *p = k_heap_alloc(&mad_heap, sizeof(*p) + bytes, K_NO_WAIT);
    if (!p) return NULL;
    p->bytes = bytes;
    used += bytes;
    if (used > peak) peak = used;
    return p + 1;
}
void opensdk_mad_free(void *ptr)
{
    if (!ptr) return;
    union allocation *p = (union allocation *)ptr - 1;
    used -= p->bytes;
    k_heap_free(&mad_heap, p);
}
void *opensdk_mad_calloc(size_t count, size_t bytes)
{
    if (bytes && count > SIZE_MAX / bytes) return NULL;
    size_t total = count * bytes;
    void *p = opensdk_mad_malloc(total);
    if (p) memset(p, 0, total);
    return p;
}
size_t opensdk_mad_heap_used(void) { return used; }
size_t opensdk_mad_heap_peak(void) { return peak; }
