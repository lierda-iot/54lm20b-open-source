#include "e_badge_album_service.h"
#include "e_badge_album_store.h"
#include "e_badge_audio.h"
#include "e_badge_display.h"
#include "audio_recorder_store.h"
#include "e_badge_album_clock.h"
#include <zephyr/kernel.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/logging/log.h>
#include <errno.h>
#include <string.h>
LOG_MODULE_REGISTER(e_badge_album, LOG_LEVEL_INF);
BUILD_ASSERT(DT_REG_ADDR(DT_NODELABEL(album_storage)) == 0x200000U &&
             DT_REG_SIZE(DT_NODELABEL(album_storage)) == EB_ALBUM_BYTES, "Album partition bounds");
struct eb_album_request
{
    uint8_t op;
    const uint8_t *data;
    size_t size;
    uint32_t arg, extra;
    int result;
    struct k_sem done;
};
struct eb_album_job
{
    unsigned index;
    uint32_t generation;
    uint16_t background;
    struct eb_album_request *request;
};
K_MSGQ_DEFINE(eb_album_jobs, sizeof(struct eb_album_job), 4, 4);
K_MUTEX_DEFINE(eb_album_state_lock);
K_MUTEX_DEFINE(eb_album_canvas_lock);
static struct eb_album_state eb_album_state = {.closed = true};
static struct eb_album_store eb_album_store;
static const struct flash_area *eb_album_area;
static uint8_t eb_album_aux[EB_ALBUM_AUX_BYTES] __aligned(16);
static struct eb_album_decoder *eb_album_decoder;
static atomic_t eb_album_close_pending;
static atomic_t eb_album_shutdown;
static atomic_t eb_album_generation, eb_album_ack, eb_album_display_claimed;
static uint32_t eb_album_current_generation;
static bool eb_album_lease;
static int64_t eb_album_import_activity;
static struct eb_album_clock eb_album_clock;
static struct
{
    int64_t start_ms;
    uint32_t frames, source_ms, decode_us, decode_max_us, refresh_us, refresh_max_us;
} eb_album_profile;
static int eb_album_flash_read(void *c, uint32_t pos, void *data, size_t size)
{
    return flash_area_read(c, pos, data, size);
}
static int eb_album_flash_write(void *c, uint32_t pos, const void *data, size_t size)
{
    return flash_area_write(c, pos, data, size);
}
static int eb_album_flash_erase(void *c, uint32_t pos, size_t size)
{
    return flash_area_erase(c, pos, size);
}
static void eb_album_yield(void *c)
{
    ARG_UNUSED(c);
    k_yield();
}
static bool eb_album_cancelled(void *c)
{
    ARG_UNUSED(c);
    return (uint32_t)atomic_get(&eb_album_generation) != eb_album_current_generation;
}
static int eb_album_read_image(void *c, uint32_t pos, void *data, size_t size)
{
    return eb_album_store_read(&eb_album_store, (uintptr_t)c, pos, data, size);
}
void e_badge_album_snapshot(struct eb_album_state *out)
{
    k_mutex_lock(&eb_album_state_lock, K_FOREVER);
    *out = eb_album_state;
    k_mutex_unlock(&eb_album_state_lock);
}
static void eb_album_status(int error)
{
    k_mutex_lock(&eb_album_state_lock, K_FOREVER);
    if (!eb_album_state.viewing) { eb_album_state.error = error; }
    eb_album_state.count = eb_album_store.count;
    eb_album_state.importing = eb_album_store.active;
    eb_album_state.owned = eb_album_store.owned;
    eb_album_state.committed = eb_album_store.committed;
    k_mutex_unlock(&eb_album_state_lock);
}
static void eb_album_release(void)
{
    eb_album_decoder = NULL;
    if (eb_album_lease)
    {
        e_badge_audio_album_release(); eb_album_lease = false;
    }
}
/* The expanded album overlaps the old music and album partitions. Protect old
 * committed audio until a separate legacy-erasure flag explicitly allows it. */
static int eb_album_detect_legacy(bool *found)
{
    *found = false;
    /* A valid ALB1 reservation proves explicit migration already occurred. */
    if (eb_album_store.owned) { return 0; }
    uint8_t h[64];
    for (uint32_t pos = 0; pos < EB_ALBUM_BYTES; pos += AUDIO_RECORDER_BLOCK_BYTES)
    {
        int ret = flash_area_read(eb_album_area, pos, h, sizeof(h));
        if (ret) { return ret; }
        if (audio_recorder_store_is_recording_header(h, sizeof(h))) { *found = true; }
        if (!memcmp(h, "MUS1", 4) && sys_get_le32(h + 4) == 1 &&
            sys_get_le32(h + 8) == 64 && sys_get_le32(h + 56) == eb_album_crc32(0, h, 56) &&
            sys_get_le32(h + 60) == 0x444f4f47U) { *found = true; }
    }
    const unsigned ids[] = {PARTITION_ID(music_storage), PARTITION_ID(recorder_storage)};
    const uint32_t limits[] = {0x100000U - 4096U, 0x200000U - 4096U};
    for (unsigned i = 0; i < ARRAY_SIZE(ids); ++i)
    {
        const struct flash_area *area;
        int ret = flash_area_open(ids[i], &area);
        if (ret) { return ret; }
        ret = flash_area_read(area, 0, h, sizeof(h));
        flash_area_close(area);
        if (ret) { return ret; }
        if (!memcmp(h, "MUS1", 4) && sys_get_le32(h + 4) == 1 &&
            sys_get_le32(h + 8) == 64 && sys_get_le32(h + 56) == eb_album_crc32(0, h, 56) &&
            sys_get_le32(h + 60) == 0x444f4f47U && sys_get_le32(h + 24) > limits[i])
        { *found = true; }
    }
    return 0;
}
static int eb_album_handle_transfer(struct eb_album_request *r)
{
    /* Read-only firmware metadata; does not depend on a valid album index. */
    if (r->op == EB_ALBUM_LAYOUT)
    {
        if (r->size) { return -EINVAL; }
        r->arg = DT_REG_ADDR(DT_NODELABEL(album_storage));
        r->extra = DT_REG_SIZE(DT_NODELABEL(album_storage));
        return 0;
    }
    if (!eb_album_area) { return -ENODEV; }
    if (r->op == EB_ALBUM_INFO)
    {
        if (r->size) { return -EINVAL; }
        r->arg = EB_ALBUM_BYTES - EB_ALBUM_DATA;
        r->extra = (eb_album_store.owned ? 1U : 0) | (eb_album_store.committed ? 2U : 0) |
            (eb_album_state.legacy ? 4U : 0) | 8U /* EBD1 supported */ | (eb_album_store.count << 8);
        return 0;
    }
    if (r->op == EB_ALBUM_BEGIN)
    {
        if (r->size != 12 || sys_get_le32(r->data + 8) & ~3U) { return -EINVAL; }
        if (atomic_get(&eb_album_display_claimed) || eb_album_store.active) { return -EBUSY; }
        uint32_t flags = sys_get_le32(r->data + 8);
        if (!(flags & 1U)) { return -EACCES; }
        bool legacy;
        int ret = eb_album_detect_legacy(&legacy);
        if (ret) { return ret; }
        if (legacy && !(flags & 2U)) { return -EEXIST; }
        ret = e_badge_audio_album_acquire();
        if (ret) { return ret; }
        eb_album_lease = true;
        ret = eb_album_store_begin(&eb_album_store, sys_get_le32(r->data), sys_get_le32(r->data + 4), true);
        if (ret) { eb_album_release(); }
        eb_album_import_activity = k_uptime_get();
        return ret;
    }
    if (r->op == EB_ALBUM_DATA_CMD)
    {
        if (r->size < 5 || r->size > 516) { return -EINVAL; }
        int ret = eb_album_store_append(&eb_album_store, sys_get_le32(r->data), r->data + 4, r->size - 4);
        eb_album_import_activity = k_uptime_get(); r->arg = eb_album_store.cursor;
        return ret;
    }
    if (r->op == EB_ALBUM_END)
    {
        if (r->size) { return -EINVAL; }
        if (!eb_album_store.active) { return -EPIPE; }
        int ret = eb_album_store_finish(&eb_album_store);
        if (ret) { eb_album_store_abort(&eb_album_store); }
        else
        {
            k_mutex_lock(&eb_album_state_lock, K_FOREVER);
            eb_album_state.legacy = false;
            k_mutex_unlock(&eb_album_state_lock);
        }
        eb_album_release();
        LOG_INF("Album import complete: files=%u error=%d", eb_album_store.count, ret);
        return ret;
    }
    if (r->op == EB_ALBUM_ABORT)
    {
        if (r->size) { return -EINVAL; }
        if (eb_album_store.active) { eb_album_store_abort(&eb_album_store); eb_album_release(); }
        return 0;
    }
    return -ENOTSUP;
}
static void eb_album_decode(void)
{
    k_mutex_lock(&eb_album_canvas_lock, K_FOREVER);
    struct eb_album_frame frame;
    uint64_t begin = k_cycle_get_64();
    int ret = eb_album_codec_next(eb_album_decoder, &frame);
    uint32_t decode_us = (uint32_t)k_cyc_to_us_floor64(k_cycle_get_64() - begin);
    if (eb_album_cancelled(NULL))
    { k_mutex_unlock(&eb_album_canvas_lock); return; }
    k_mutex_lock(&eb_album_state_lock, K_FOREVER);
    if (ret == 1)
    {
        eb_album_state.frame = frame; ++eb_album_state.serial;
        eb_album_state.present_at_ms = eb_album_clock_publish(&eb_album_clock, k_uptime_get(), frame.delay_ms);
        eb_album_state.decode_us = decode_us;
    }
    else if (ret < 0)
    {
        eb_album_state.error = ret;
        memset(&eb_album_state.frame, 0, sizeof(eb_album_state.frame));
    }
    else { eb_album_state.finished = true; }
    k_mutex_unlock(&eb_album_state_lock);
    if (ret <= 0) { eb_album_decoder = NULL; }
    k_mutex_unlock(&eb_album_canvas_lock);
}
static void eb_album_worker(void *a, void *b, void *c)
{
    ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(c);
    int ret = flash_area_open(PARTITION_ID(album_storage), &eb_album_area);
    if (!ret && (!device_is_ready(eb_album_area->fa_dev) || eb_album_area->fa_size != EB_ALBUM_BYTES ||
        flash_get_write_block_size(eb_album_area->fa_dev) != 1)) { ret = -ENODEV; }
    if (ret) { eb_album_area = NULL; }
    if (!ret)
    {
        struct eb_album_store_io io = {.context = (void *)eb_album_area, .read = eb_album_flash_read,
            .write = eb_album_flash_write, .erase = eb_album_flash_erase, .yield = eb_album_yield};
        ret = eb_album_store_init(&eb_album_store, &io);
    }
    bool legacy = false;
    if (!ret) { ret = eb_album_detect_legacy(&legacy); }
    k_mutex_lock(&eb_album_state_lock, K_FOREVER);
    eb_album_state.ready = eb_album_area && device_is_ready(eb_album_area->fa_dev);
    eb_album_state.legacy = legacy;
    k_mutex_unlock(&eb_album_state_lock);
    eb_album_status(ret);
    LOG_INF("Album ready: files=%u error=%d; no automatic format", eb_album_store.count, ret);
    for (;;)
    {
        if (atomic_get(&eb_album_shutdown) && !eb_album_store.active)
        {
            eb_album_release();
            return;
        }
        if (atomic_cas(&eb_album_close_pending, 1, 0))
        {
            k_mutex_lock(&eb_album_canvas_lock, K_FOREVER);
            if (atomic_get(&eb_album_display_claimed))
            {
                eb_album_lease = true;
                eb_album_release();
                atomic_clear(&eb_album_display_claimed);
            }
            k_mutex_lock(&eb_album_state_lock, K_FOREVER);
            eb_album_state.viewing = false;
            eb_album_state.closed = true;
            memset(&eb_album_state.frame, 0, sizeof(eb_album_state.frame));
            k_mutex_unlock(&eb_album_state_lock);
            k_mutex_unlock(&eb_album_canvas_lock);
        }
        struct eb_album_job job;
        if (!k_msgq_get(&eb_album_jobs, &job, K_MSEC(5)))
        {
            if (job.request)
            {
                job.request->result = eb_album_handle_transfer(job.request);
                if (job.request->op != EB_ALBUM_LAYOUT) { eb_album_status(job.request->result); }
                k_sem_give(&job.request->done);
            }
            else if (job.generation == (uint32_t)atomic_get(&eb_album_generation))
            {
                eb_album_current_generation = job.generation;
                eb_album_lease = true; eb_album_decoder = NULL;
                struct eb_album_io io = {.context = (void *)(uintptr_t)job.index,
                    .read = eb_album_read_image, .cancelled = eb_album_cancelled};
                ret = eb_album_store_prepare(&eb_album_store, job.index, &io);
                if (eb_album_cancelled(NULL)) { continue; }
                if (!ret)
                {
                    /* The UI retires the old image before queuing this job.
                     * Open parses metadata only; canvas writes in next() are locked. */
                    ret = eb_album_codec_open(&eb_album_decoder, &io, e_badge_display_audio_buffer(),
                        e_badge_display_audio_buffer_size(), eb_album_aux, sizeof(eb_album_aux), job.background);
                }
                if (eb_album_cancelled(NULL)) { continue; }
                k_mutex_lock(&eb_album_state_lock, K_FOREVER);
                eb_album_state.viewing = true; eb_album_state.closed = false; eb_album_state.index = job.index;
                eb_album_state.error = ret;
                memset(&eb_album_state.frame, 0, sizeof(eb_album_state.frame));
                if (job.index < eb_album_store.count)
                { memcpy(eb_album_state.name, eb_album_store.entries[job.index].name, sizeof(eb_album_state.name)); }
                k_mutex_unlock(&eb_album_state_lock);
                if (!ret && !eb_album_cancelled(NULL)) { eb_album_decode(); }
            }
        }
        else if (eb_album_decoder && !eb_album_cancelled(NULL) &&
            (uint32_t)atomic_get(&eb_album_ack) == eb_album_state.serial)
        { eb_album_decode(); }
        if (eb_album_store.active && k_uptime_get() - eb_album_import_activity > 30000)
        {
            eb_album_store_abort(&eb_album_store); eb_album_release(); eb_album_status(-ETIMEDOUT);
        }
    }
}
K_THREAD_STACK_DEFINE(eb_album_stack, 4096);
static struct k_thread eb_album_thread;
bool e_badge_album_service_shutdown(void)
{
    if (atomic_cas(&eb_album_shutdown, 0, 1))
    {
        atomic_inc(&eb_album_generation);
    }
    return k_thread_join(&eb_album_thread, K_NO_WAIT) == 0;
}

void e_badge_album_service_init(void)
{
    k_thread_create(&eb_album_thread, eb_album_stack, K_THREAD_STACK_SIZEOF(eb_album_stack),
        eb_album_worker, NULL, NULL, NULL, 7, 0, K_NO_WAIT);
}
int e_badge_album_service_open(unsigned index, uint16_t background)
{
    struct eb_album_state state;
    e_badge_album_snapshot(&state);
    if (state.importing) { return -EBUSY; }
    uint32_t generation = atomic_inc(&eb_album_generation) + 1U;
    struct eb_album_job job = {.index = index, .background = background, .generation = generation};
    atomic_set(&eb_album_display_claimed, 1);
    k_mutex_lock(&eb_album_state_lock, K_FOREVER);
    eb_album_state.closed = false;
    eb_album_state.finished = false;
    eb_album_state.error = 0;
    eb_album_clock = (struct eb_album_clock){0};
    memset(&eb_album_profile, 0, sizeof(eb_album_profile));
    eb_album_profile.start_ms = k_uptime_get();
    memset(&eb_album_state.frame, 0, sizeof(eb_album_state.frame));
    k_mutex_unlock(&eb_album_state_lock);
    int ret = k_msgq_put(&eb_album_jobs, &job, K_NO_WAIT);
    return ret;
}
void e_badge_album_service_close(void)
{
    atomic_inc(&eb_album_generation);
    atomic_set(&eb_album_close_pending, 1);
}
void e_badge_album_frame_ack(uint32_t serial, uint32_t refresh_us)
{
    k_mutex_lock(&eb_album_state_lock, K_FOREVER);
    if (serial == eb_album_state.serial && eb_album_state.frame.pixels &&
        serial != (uint32_t)atomic_get(&eb_album_ack))
    {
        int64_t now = k_uptime_get();
        if (!eb_album_clock.started)
        {
            LOG_INF("[Album] first frame format=%u elapsed=%ums decode=%uus refresh=%uus",
                eb_album_state.frame.format, (unsigned)(now - eb_album_profile.start_ms),
                eb_album_state.decode_us, refresh_us);
        }
        eb_album_clock_present(&eb_album_clock, now - (refresh_us + 999U) / 1000U, eb_album_state.frame.delay_ms);
        if (eb_album_state.frame.animated)
        {
            if (eb_album_state.frame.index == 1)
            {
                if (eb_album_profile.frames)
                {
                    LOG_INF("[GIF] cycle frames=%u elapsed=%ums source=%ums decode_avg=%uus max=%uus refresh_avg=%uus max=%uus",
                        eb_album_profile.frames, (unsigned)(now - eb_album_profile.start_ms), eb_album_profile.source_ms,
                        eb_album_profile.decode_us / eb_album_profile.frames, eb_album_profile.decode_max_us,
                        eb_album_profile.refresh_us / eb_album_profile.frames, eb_album_profile.refresh_max_us);
                }
                memset(&eb_album_profile, 0, sizeof(eb_album_profile));
                eb_album_profile.start_ms = now;
            }
            ++eb_album_profile.frames; eb_album_profile.source_ms += eb_album_state.frame.delay_ms;
            eb_album_profile.decode_us += eb_album_state.decode_us; eb_album_profile.refresh_us += refresh_us;
            if (eb_album_state.decode_us > eb_album_profile.decode_max_us)
            { eb_album_profile.decode_max_us = eb_album_state.decode_us; }
            if (refresh_us > eb_album_profile.refresh_max_us) { eb_album_profile.refresh_max_us = refresh_us; }
        }
        atomic_set(&eb_album_ack, serial);
    }
    k_mutex_unlock(&eb_album_state_lock);
}
void e_badge_album_frame_lock(void)
{
    k_mutex_lock(&eb_album_canvas_lock, K_FOREVER);
}
void e_badge_album_frame_unlock(void)
{
    k_mutex_unlock(&eb_album_canvas_lock);
}
int e_badge_album_transfer(uint8_t op, const uint8_t *data, size_t size, uint32_t *arg, uint32_t *extra)
{
    struct eb_album_request request = {.op = op, .data = data, .size = size};
    k_sem_init(&request.done, 0, 1);
    struct eb_album_job job = {.request = &request};
    int ret = k_msgq_put(&eb_album_jobs, &job, K_FOREVER);
    if (!ret)
    {
        k_sem_take(&request.done, K_FOREVER);
        ret = request.result; *arg = request.arg; *extra = request.extra;
    }
    return ret;
}
