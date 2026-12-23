#include "audio_recorder_service.h"
#include "e_badge_audio.h"
#include "audio_recorder_session.h"
#include "audio_recorder_ring.h"
#include "audio_recorder_opus.h"
#include "audio_recorder_store.h"
#include "liot_codec.h"
#include "liot_codecDev.h"
#include "liot_codec_port.h"

#include <errno.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/drivers/regulator.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(audio_recorder_service, LOG_LEVEL_INF);
LIOT_ADD_CODEC(liot_codecDev_ES8375);
BUILD_ASSERT(CONFIG_OPENSDK_CODEC_ES8375, "Recorder requires the fitted ES8375");
BUILD_ASSERT(!IS_ENABLED(CONFIG_OPENSDK_CODEC_ES8311), "ES8311 is not fitted to this BADGE");
BUILD_ASSERT(DT_NODE_HAS_COMPAT(DT_ALIAS(audio_codec), everest_es8375), "Codec selection mismatch");
BUILD_ASSERT(AUDIO_RECORDER_PCM_BYTES == 960000U, "Recording duration changed");
BUILD_ASSERT(AUDIO_RECORDER_BUFFER_BYTES == 24000U, "Expected 1.5 second ring");

#ifndef AUDIO_RECORDER_EXTERNAL_BUFFER
static uint8_t audio_recorder_ram[AUDIO_RECORDER_BUFFER_BYTES] __aligned(4);
#else
static uint8_t *audio_recorder_ram;
#endif
static size_t audio_recorder_workspace_size;
static struct audio_recorder_opus audio_recorder_opus;
static struct audio_recorder_ring audio_recorder_fifo;
K_MUTEX_DEFINE(audio_recorder_fifo_lock);
static struct audio_recorder_pcm_accumulator audio_recorder_pcm;
static struct audio_recorder_reader audio_recorder_reader;
static uint32_t audio_recorder_queue_peak;
static uint32_t audio_recorder_push_wait_max;
static bool audio_recorder_profile_active;
static struct {
    uint64_t io_us_total;
    uint32_t read_us_max, write_us_max, erase_us_max, reported_frames;
} audio_recorder_profile;

static uint64_t audio_recorder_clock_us(void)
{
    return k_cyc_to_us_floor64(k_cycle_get_64());
}
static void audio_recorder_profile_io(uint64_t begin, uint32_t *maximum)
{
    uint64_t elapsed = audio_recorder_clock_us() - begin;
    audio_recorder_profile.io_us_total += elapsed;
    if (elapsed > *maximum) *maximum = (uint32_t)elapsed;
}
static atomic_t audio_recorder_paused;
static atomic_t audio_recorder_idle_prepare_allowed = ATOMIC_INIT(1);
static const struct device *const audio_recorder_mic_supply = DEVICE_DT_GET(DT_ALIAS(mic_power));
static size_t audio_recorder_cached_bytes;
static struct audio_recorder_store audio_recorder_storage;
static struct audio_recorder_state audio_recorder_snapshot;
static liot_codec_handle_t audio_recorder_codec;
static bool audio_recorder_codec_fault;
static bool audio_recorder_capture_fault;
static bool audio_recorder_record;
static uint32_t audio_recorder_tx_accepted;
static uint32_t audio_recorder_rx_accepted;
static uint32_t audio_recorder_logged_second;
static uint32_t audio_recorder_processed_bytes;
static int64_t audio_recorder_last_tx_publish;
static int64_t audio_recorder_capture_begin_ms;
static uint32_t audio_recorder_active_generation;
static atomic_t audio_recorder_generation;
K_MUTEX_DEFINE(audio_recorder_state_mutex);
K_SEM_DEFINE(audio_recorder_boot, 0, 1);
K_SEM_DEFINE(audio_recorder_drained, 0, 1);

/* Producer only writes free ring space. Writer returns a block AFTER Flash
 * readback succeeds. Metadata is locked; the immutable peek remains reserved
 * during Flash I/O. Command worker joins the writer before retry/reuse. */
static atomic_t audio_recorder_stream_available;
static atomic_t audio_recorder_stream_written;
static atomic_t audio_recorder_stream_error;
static atomic_t audio_recorder_stream_closed;
K_SEM_DEFINE(audio_recorder_stream_start, 0, 1);
K_SEM_DEFINE(audio_recorder_stream_wake, 0, 1);
K_SEM_DEFINE(audio_recorder_stream_done, 0, 1);
K_SEM_DEFINE(audio_recorder_stream_space, 0, 1);

enum audio_recorder_operation { AUDIO_RECORDER_COMMAND_RECORD, AUDIO_RECORDER_COMMAND_SAVE,
                                AUDIO_RECORDER_COMMAND_SHUTDOWN,
                                AUDIO_RECORDER_COMMAND_PLAY, AUDIO_RECORDER_COMMAND_DELETE, AUDIO_RECORDER_COMMAND_CLEAN };
struct audio_recorder_command
{
    enum audio_recorder_operation operation;
    uint32_t id;
    uint32_t generation;
};
K_MSGQ_DEFINE(audio_recorder_commands, sizeof(struct audio_recorder_command), 1, 4);

static bool audio_recorder_cancelled(void *context)
{
    (void)context;
    return (uint32_t)atomic_get(&audio_recorder_generation) != audio_recorder_active_generation;
}

static void audio_recorder_publish_phase(enum audio_recorder_phase phase, int error)
{
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    audio_recorder_snapshot.phase = phase;
    audio_recorder_snapshot.error = error;
    if (audio_recorder_codec_fault)
    {
        audio_recorder_snapshot.ready = false;
    }
    k_mutex_unlock(&audio_recorder_state_mutex);
}

static void audio_recorder_publish_history(void)
{
    struct audio_recorder_store_stats usage;
    audio_recorder_store_stats(&audio_recorder_storage, &usage);
    LOG_INF("[SPACE] clips=%u payload=%u PCM=%u free=%u blocks: free=%u live=%u unknown=%u active=%u reclaim=%u formats: PCM=%u Opus=%u",
        audio_recorder_storage.count, usage.payload_bytes, usage.pcm_bytes, usage.free_bytes,
        usage.free_blocks, usage.live_blocks, usage.unknown_blocks, usage.active_blocks, usage.reclaimable_blocks,
        usage.pcm_clips, usage.opus_clips);
    if (usage.legacy_music_bytes) LOG_WRN("[SPACE] old MUS1 music header at recording+0: MP3=%u bytes; retained until explicit cleanup",
        usage.legacy_music_bytes);
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    audio_recorder_snapshot.count = audio_recorder_storage.count;
    audio_recorder_snapshot.stored_bytes = usage.payload_bytes;
    audio_recorder_snapshot.protected_bytes = (uint32_t)usage.unknown_blocks * AUDIO_RECORDER_BLOCK_BYTES;
    audio_recorder_snapshot.free_bytes = audio_recorder_store_free_bytes(&audio_recorder_storage);
    audio_recorder_snapshot.storage_low = audio_recorder_store_nearly_full(audio_recorder_snapshot.free_bytes);
    audio_recorder_snapshot.storage_full = audio_recorder_snapshot.free_bytes == 0;
    memset(audio_recorder_snapshot.clips, 0, sizeof(audio_recorder_snapshot.clips));
    for (unsigned int i = 0; i < audio_recorder_storage.count; ++i)
    {
        audio_recorder_snapshot.clips[i] = audio_recorder_storage.entries[i].clip;
    }
    ++audio_recorder_snapshot.history_generation;
    k_mutex_unlock(&audio_recorder_state_mutex);
}

static int audio_recorder_flash_read(void *context, uint32_t offset, void *data, size_t size)
{
    uint64_t begin = audio_recorder_profile_active ? audio_recorder_clock_us() : 0;
    int ret = flash_area_read(context, offset, data, size);
    if (audio_recorder_profile_active) audio_recorder_profile_io(begin, &audio_recorder_profile.read_us_max);
    return ret;
}

static int audio_recorder_flash_write(void *context, uint32_t offset, const void *data, size_t size)
{
    uint64_t begin = audio_recorder_profile_active ? audio_recorder_clock_us() : 0;
    int ret = flash_area_write(context, offset, data, size);
    if (audio_recorder_profile_active) audio_recorder_profile_io(begin, &audio_recorder_profile.write_us_max);
    return ret;
}

static int audio_recorder_flash_erase(void *context, uint32_t offset, size_t size)
{
    uint64_t begin = audio_recorder_profile_active ? audio_recorder_clock_us() : 0;
    int ret = flash_area_erase(context, offset, size);
    if (audio_recorder_profile_active) audio_recorder_profile_io(begin, &audio_recorder_profile.erase_us_max);
    return ret;
}

static void audio_recorder_worker_yield(void *context)
{
    (void)context;
    k_yield();
}

static void audio_recorder_publish_space(uint32_t queued_pcm)
{
    uint32_t free = audio_recorder_store_free_bytes(&audio_recorder_storage);
    uint32_t reserved = ((queued_pcm + AUDIO_RECORDER_OPUS_FRAME_BYTES - 1U) /
        AUDIO_RECORDER_OPUS_FRAME_BYTES + 1U) * AUDIO_RECORDER_OPUS_PACKET_BYTES;
    free = free > reserved ? free - reserved : 0;
    bool low = audio_recorder_store_nearly_full(free);
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    bool notify = low && !audio_recorder_snapshot.storage_low;
    audio_recorder_snapshot.free_bytes = free;
    audio_recorder_snapshot.storage_low = low;
    k_mutex_unlock(&audio_recorder_state_mutex);
    if (notify) LOG_WRN("[SAVE] recording space <=2%%: remaining=%u bytes", free);
}

/* Consumer only, or after it has joined. These wall times include preemption. */
static void audio_recorder_profile_log(bool force)
{
    uint32_t frames = audio_recorder_opus.encode_calls;
    if (!frames || (!force && frames < audio_recorder_profile.reported_frames + 100U)) return;
    audio_recorder_profile.reported_frames = frames;
    LOG_INF("[PIPE] frames=%u enc_avg_us=%u enc_max_us=%u IO_avg_us=%u read_max_us=%u write_max_us=%u erase_max_us=%u backlog=%u/%u",
        frames, (unsigned)(audio_recorder_opus.encode_us_total / frames), audio_recorder_opus.encode_us_max,
        (unsigned)(audio_recorder_profile.io_us_total / frames), audio_recorder_profile.read_us_max,
        audio_recorder_profile.write_us_max, audio_recorder_profile.erase_us_max,
        (unsigned)((uint32_t)atomic_get(&audio_recorder_stream_available) -
            (uint32_t)atomic_get(&audio_recorder_stream_written)), AUDIO_RECORDER_BUFFER_BYTES);
}

static void audio_recorder_flash_worker(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    for (;;)
    {
        k_sem_take(&audio_recorder_stream_start, K_FOREVER);
        uint32_t offset = audio_recorder_fifo.consumed;
        int64_t prepare_begin = k_uptime_get();
        int prepared = audio_recorder_storage.stream_slot >= 0 ?
            audio_recorder_store_resume(&audio_recorder_storage) :
            audio_recorder_store_begin_opus(&audio_recorder_storage);

        if (prepared != 0)
        {
            LOG_ERR("[SAVE] background prepare failed: ret=%d", prepared);
            atomic_set(&audio_recorder_stream_error, prepared);
            k_sem_give(&audio_recorder_stream_space);
            k_sem_give(&audio_recorder_stream_done);
            continue;
        }
        LOG_INF("[SAVE] streaming slot=%d ready: prepare_ms=%u (capture runs independently)",
            audio_recorder_storage.stream_slot, (unsigned int)(k_uptime_get() - prepare_begin));
        for (;;)
        {
            uint32_t available = (uint32_t)atomic_get(&audio_recorder_stream_available);
            bool closed = atomic_get(&audio_recorder_stream_closed) != 0;
            /* Acquire the final published count after observing close. */
            if (closed) available = (uint32_t)atomic_get(&audio_recorder_stream_available);
            if (available - offset >= AUDIO_RECORDER_OPUS_FRAME_BYTES || (closed && offset < available))
            {
                uint8_t frame[AUDIO_RECORDER_OPUS_FRAME_BYTES];
                size_t count = MIN(sizeof(frame), available - offset);
                k_mutex_lock(&audio_recorder_fifo_lock, K_FOREVER);
                size_t start = audio_recorder_fifo.consumed % audio_recorder_fifo.capacity;
                size_t first = MIN(count, audio_recorder_fifo.capacity - start);
                memcpy(frame, audio_recorder_fifo.data + start, first);
                memcpy(frame + first, audio_recorder_fifo.data, count - first);
                k_mutex_unlock(&audio_recorder_fifo_lock);
                int ret = audio_recorder_opus_append(&audio_recorder_opus, &audio_recorder_storage, frame, count);
                if (ret != 0)
                {
                    LOG_ERR("[SAVE] Opus write failed: PCM_offset=%u ret=%d pending_packet=%u", offset, ret,
                            audio_recorder_opus.pending_bytes);
                    atomic_set(&audio_recorder_stream_error, ret);
                    k_sem_give(&audio_recorder_stream_space);
                    break;
                }
                k_mutex_lock(&audio_recorder_fifo_lock, K_FOREVER);
                audio_recorder_ring_consume(&audio_recorder_fifo, count);
                k_mutex_unlock(&audio_recorder_fifo_lock);
                offset += (uint32_t)count;
                atomic_set(&audio_recorder_stream_written, (atomic_val_t)offset);
                k_sem_give(&audio_recorder_stream_space);
                audio_recorder_publish_space((uint32_t)atomic_get(&audio_recorder_stream_available) - offset);
                audio_recorder_profile_log(false);
                continue;
            }
            if (closed && offset == available)
            {
                if (available) {
                    int ret = audio_recorder_opus_finish(&audio_recorder_opus, &audio_recorder_storage);
                    if (ret) atomic_set(&audio_recorder_stream_error, ret);
                }
                break;
            }
            k_sem_take(&audio_recorder_stream_wake, K_FOREVER);
        }
        k_sem_give(&audio_recorder_stream_done);
    }
}
/* silk_encode_frame_FIX has ~9.5 KiB of ordinary locals even with the
 * pseudo-stack. Keep its call chain off the capture thread's 8 KiB stack. */
K_THREAD_DEFINE(audio_recorder_flash_thread, 16384, audio_recorder_flash_worker,
                NULL, NULL, NULL, 5, 0, 0);

static void audio_recorder_stream_begin(void)
{
    audio_recorder_fifo = (struct audio_recorder_ring){
        .data = audio_recorder_ram, .capacity = AUDIO_RECORDER_BUFFER_BYTES};
    audio_recorder_pcm_reset(&audio_recorder_pcm);
    audio_recorder_queue_peak = 0;
    audio_recorder_push_wait_max = 0;
    memset(&audio_recorder_profile, 0, sizeof(audio_recorder_profile));
    audio_recorder_profile_active = true;
    k_sem_reset(&audio_recorder_stream_space);
    k_sem_reset(&audio_recorder_stream_wake);
    atomic_set(&audio_recorder_stream_available, 0);
    atomic_set(&audio_recorder_stream_written, 0);
    atomic_set(&audio_recorder_stream_error, 0);
    atomic_set(&audio_recorder_stream_closed, 0);
    k_sem_give(&audio_recorder_stream_start);
}

static int audio_recorder_stream_end(void)
{
    atomic_set(&audio_recorder_stream_closed, 1);
    k_sem_give(&audio_recorder_stream_wake);
    k_sem_take(&audio_recorder_stream_done, K_FOREVER);
    audio_recorder_profile_active = false;
    audio_recorder_profile_log(true);
    return (int)atomic_get(&audio_recorder_stream_error);
}

static void audio_recorder_fifo_lock_take(void *context)
{ ARG_UNUSED(context); k_mutex_lock(&audio_recorder_fifo_lock, K_FOREVER); }
static void audio_recorder_fifo_lock_release(void *context)
{ ARG_UNUSED(context); k_mutex_unlock(&audio_recorder_fifo_lock); }
static uint64_t audio_recorder_fifo_time(void *context)
{ ARG_UNUSED(context); return (uint64_t)k_uptime_get(); }
static int audio_recorder_fifo_error(void *context)
{ ARG_UNUSED(context); return (int)atomic_get(&audio_recorder_stream_error); }
static int audio_recorder_fifo_wait(void *context, uint32_t remaining_ms)
{ ARG_UNUSED(context); return k_sem_take(&audio_recorder_stream_space, K_MSEC(remaining_ms)); }
static const struct audio_recorder_ring_wait_io audio_recorder_fifo_wait_io = {
    .lock = audio_recorder_fifo_lock_take, .unlock = audio_recorder_fifo_lock_release,
    .now_ms = audio_recorder_fifo_time, .error = audio_recorder_fifo_error, .wait_space = audio_recorder_fifo_wait,
};

static int audio_recorder_capture_chunk(void *context, const uint8_t *pcm, size_t size)
{
    ARG_UNUSED(context);
    uint64_t begin = audio_recorder_clock_us();
    /* Two I2S periods, below the 8-block RX transport queue (256 ms). */
    int ret = audio_recorder_ring_push_wait(&audio_recorder_fifo, pcm, size,
        &audio_recorder_fifo_wait_io, 64U);
    uint32_t elapsed = (uint32_t)(audio_recorder_clock_us() - begin);
    if (elapsed > audio_recorder_push_wait_max) audio_recorder_push_wait_max = elapsed;
    k_mutex_lock(&audio_recorder_fifo_lock, K_FOREVER);
    uint32_t available = audio_recorder_fifo.produced;
    uint32_t backlog = available - audio_recorder_fifo.consumed;
    if (backlog > audio_recorder_queue_peak) audio_recorder_queue_peak = backlog;
    k_mutex_unlock(&audio_recorder_fifo_lock);
    if (ret) {
        if (ret == -ENOBUFS)
            LOG_WRN("[REC] ring full after bounded wait: backlog=%u capacity=%u; saving accepted prefix",
                available - (uint32_t)atomic_get(&audio_recorder_stream_written), AUDIO_RECORDER_BUFFER_BYTES);
        else
            LOG_ERR("[REC] enqueue stopped by writer: ret=%d backlog=%u", ret, backlog);
        return ret;
    }
    audio_recorder_pcm_update(&audio_recorder_pcm, pcm, size);
    atomic_set(&audio_recorder_stream_available, available);
    k_sem_give(&audio_recorder_stream_wake);
    return 0;
}

/* The NOR driver can fail before USB logging is connected. Repeat only the
 * read-only identification commands here, so application logs retain evidence
 * of a bus/power failure versus an unsupported SFDP table. Never erase or write
 * an uninitialized device. */
static void audio_recorder_flash_diagnose(struct audio_recorder_flash_probe *probe)
{
    static const struct spi_dt_spec spi = SPI_DT_SPEC_GET(DT_NODELABEL(recorder_flash),
        SPI_OP_MODE_MASTER | SPI_WORD_SET(8) | SPI_TRANSFER_MSB);
    uint8_t command[] = {0x9f};
    uint8_t id[3] = {0};
    const struct spi_buf tx = {.buf = command, .len = sizeof(command)};
    const struct spi_buf_set tx_set = {.buffers = &tx, .count = 1};
    struct spi_buf rx[] = {{.buf = NULL, .len = sizeof(command)},
                           {.buf = id, .len = sizeof(id)}};
    const struct spi_buf_set rx_set = {.buffers = rx, .count = ARRAY_SIZE(rx)};

    probe->attempted = true;
    probe->id_error = -ENODEV;
    probe->sfdp_error = -ENODATA;
    if (!spi_is_ready_dt(&spi))
    {
        LOG_ERR("Flash SPI bus/CS unavailable: bus=%s ready=%u", spi.bus->name,
                device_is_ready(spi.bus));
        return;
    }
    int ret = spi_transceive_dt(&spi, &tx_set, &rx_set);

    probe->id_error = ret;
    memcpy(probe->id, id, sizeof(id));
    LOG_ERR("Flash read-only RDID: ret=%d ID=%02x %02x %02x (expected 85 60 16)",
            ret, id[0], id[1], id[2]);
    if (ret != 0)
    {
        return;
    }
    uint8_t sfdp_command[] = {0x5a, 0, 0, 0, 0};
    uint8_t header[8] = {0};
    const struct spi_buf sfdp_tx = {.buf = sfdp_command, .len = sizeof(sfdp_command)};
    const struct spi_buf_set sfdp_tx_set = {.buffers = &sfdp_tx, .count = 1};
    struct spi_buf sfdp_rx[] = {{.buf = NULL, .len = sizeof(sfdp_command)},
                                {.buf = header, .len = sizeof(header)}};
    const struct spi_buf_set sfdp_rx_set = {.buffers = sfdp_rx, .count = ARRAY_SIZE(sfdp_rx)};

    ret = spi_transceive_dt(&spi, &sfdp_tx_set, &sfdp_rx_set);
    probe->sfdp_error = ret;
    memcpy(probe->sfdp_magic, header, sizeof(probe->sfdp_magic));
    LOG_ERR("Flash read-only SFDP: ret=%d header=%02x %02x %02x %02x %02x %02x %02x %02x",
            ret, header[0], header[1], header[2], header[3], header[4], header[5], header[6], header[7]);
}

static int audio_recorder_storage_init(enum audio_recorder_storage_stage *stage,
                                       struct audio_recorder_flash_probe *probe)
{
    const struct device *flash = DEVICE_DT_GET(DT_NODELABEL(recorder_flash));
    const struct flash_area *area;

    *stage = AUDIO_RECORDER_STORAGE_DEVICE;
    if (!device_is_ready(flash))
    {
        LOG_ERR("Recording Flash %s is not ready; inspect spi_nor boot errors", flash->name);
        audio_recorder_flash_diagnose(probe);
        return -ENODEV;
    }
    *stage = AUDIO_RECORDER_STORAGE_PARTITION;
    int ret = flash_area_open(PARTITION_ID(recorder_storage), &area);

    if (ret != 0)
    {
        return ret;
    }
    if (area->fa_size != AUDIO_RECORDER_STORE_BYTES)
    {
        LOG_ERR("Recording partition size %u, expected %u", (unsigned int)area->fa_size,
                AUDIO_RECORDER_STORE_BYTES);
        return -EINVAL;
    }
    *stage = AUDIO_RECORDER_STORAGE_IDENTITY;
    uint8_t id[3];
    const uint8_t expected[] = {0x85, 0x60, 0x16};

    ret = flash_read_jedec_id(area->fa_dev, id);
    probe->attempted = true;
    probe->id_error = ret;
    probe->sfdp_error = -ENODATA;
    if (ret != 0)
    {
        return ret;
    }
    memcpy(probe->id, id, sizeof(id));
    LOG_INF("Recording Flash ID: %02x %02x %02x", id[0], id[1], id[2]);
    if (memcmp(id, expected, sizeof(expected)) != 0)
    {
        LOG_ERR("Unexpected recording Flash ID %02x %02x %02x", id[0], id[1], id[2]);
        return -ENODEV;
    }
    struct flash_pages_info page;

    *stage = AUDIO_RECORDER_STORAGE_LAYOUT;
    ret = flash_get_page_info_by_offs(area->fa_dev, area->fa_off, &page);
    if (ret != 0 || page.size != 4096U || area->fa_off % 4096U != 0U ||
        flash_get_write_block_size(area->fa_dev) > 4U)
    {
        return ret != 0 ? ret : -ENOTSUP;
    }
    const struct audio_recorder_store_io io = {
        .context = (void *)area,
        .read = audio_recorder_flash_read,
        .write = audio_recorder_flash_write,
        .erase = audio_recorder_flash_erase,
        .yield = audio_recorder_worker_yield,
    };

    *stage = AUDIO_RECORDER_STORAGE_HISTORY;
    ret = audio_recorder_store_init(&audio_recorder_storage, &io);
    if (ret == 0)
    {
        LOG_INF("Flash history: %u clips, %u bytes available, no automatic formatting",
                audio_recorder_storage.count, audio_recorder_store_free_bytes(&audio_recorder_storage));
    }
    return ret;
}

static void audio_recorder_publish_pcm(enum audio_recorder_audio_source source, uint32_t id, size_t bytes)
{
    if (!bytes) return;
    audio_recorder_pcm_finish(&audio_recorder_pcm);
    struct audio_recorder_pcm_stats stats = audio_recorder_pcm.stats;
    LOG_INF("[A1] %s id=%u bytes=%u peak=%u AC_RMS=%u mean=%d min=%d max=%d nonzero=%u clipped=%u",
        source == AUDIO_RECORDER_AUDIO_CAPTURE ? "capture" : "Flash CRC OK",
        id, (unsigned int)bytes, stats.peak, stats.ac_rms, stats.mean, stats.minimum, stats.maximum,
        stats.nonzero, stats.clipped);
    if (stats.nonzero == 0)
        LOG_WRN("[A1] PCM is entirely zero; no recorded signal");
    else if (stats.minimum == stats.maximum)
        LOG_WRN("[A1] PCM is constant (%d); no changing audio signal", stats.minimum);
    if (stats.clipped != 0)
        LOG_WRN("[A1] PCM reaches S16 limits: %u/%u samples", stats.clipped, stats.samples);
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    if (source == AUDIO_RECORDER_AUDIO_CAPTURE || !audio_recorder_cancelled(NULL))
    {
        audio_recorder_snapshot.audio = (struct audio_recorder_audio_diagnostic){
            .source = source, .clip_id = id, .pcm = stats, .valid = true,
            .codec_result = source == AUDIO_RECORDER_AUDIO_CAPTURE ? 0 : -EAGAIN};
    }
    k_mutex_unlock(&audio_recorder_state_mutex);
}

static void audio_recorder_publish_tx(bool final)
{
    int64_t now = k_uptime_get();
    if (!final && now - audio_recorder_last_tx_publish < 250) return;
    audio_recorder_last_tx_publish = now;
    struct liot_codec_port_audio_stats stats;

    if (liot_codec_port_audio_get_stats(&stats) != 0) return;
    if (final)
    {
        if (audio_recorder_record)
            LOG_INF("[A3] RX caller received=%u, driver received=%u, blocks=%u, stream_error=%d",
                audio_recorder_rx_accepted, stats.rx_bytes, stats.rx_blocks, stats.stream_error);
        else
            LOG_INF("[A3] TX caller accepted=%u, driver payload submitted=%u, blocks=%u, stream_error=%d",
                audio_recorder_tx_accepted, stats.tx_bytes, stats.tx_blocks, stats.stream_error);
    }
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    if (!audio_recorder_cancelled(NULL))
    {
        audio_recorder_snapshot.audio.tx_bytes = audio_recorder_tx_accepted;
        audio_recorder_snapshot.audio.dma_bytes = stats.tx_bytes;
    }
    k_mutex_unlock(&audio_recorder_state_mutex);
}

/* Device-specific read-only diagnostics. The sole recorder worker owns the
 * handle; take the service's lifecycle lock before using its HAL accessor. */
static int audio_recorder_check_codec(bool record, uint8_t volume)
{
    static const uint8_t regs[] = {0x00, 0x01, 0x0f, 0x15, 0x16, 0x19, 0x1a, 0x1f, 0x21};
    uint8_t values[ARRAY_SIZE(regs)];
    int ret = liot_codec_port_lock(LIOT_CODEC_WAIT_FOREVER);

    if (ret != 0) return ret;
    for (size_t i = 0; i < ARRAY_SIZE(regs); ++i)
    {
        ret = liot_hal_codec_read_reg(audio_recorder_codec, regs[i], &values[i]);
        if (ret != 0) break;
    }
    liot_codec_port_unlock();
    if (ret != 0) return ret;
    LOG_INF("[A2] ES8375 00=%02x 01=%02x 0F=%02x 15=%02x 16=%02x 19=%02x 1A=%02x 1F=%02x 21=%02x",
        values[0], values[1], values[2], values[3], values[4], values[5], values[6], values[7], values[8]);
    if ((values[0] & 0x80) != 0 || (values[1] & 0x80) != 0 || values[2] != 0xa6 ||
        (values[3] & 0x3f) != 0x0c) return -EIO;
    if (record) return (values[4] & 0x20) == 0 ? 0 : -EIO;
    return (values[3] & 0x40) == (volume == 0 ? 0x40 : 0) && (values[7] & 0xd0) == 0 &&
        values[8] == (uint8_t)((191U * volume + 50U) / 100U) ? 0 : -EIO;
}

static int audio_recorder_codec_close(void *context)
{
    (void)context;
    if (audio_recorder_codec == NULL)
    {
        return 0;
    }
    audio_recorder_publish_tx(true);
    int ret = liot_codec_stop(audio_recorder_codec);

    if (ret == 0)
    {
        ret = liot_codec_close(audio_recorder_codec);
    }
    if (ret == 0)
    {
        audio_recorder_codec = NULL;
    }
    else
    {
        audio_recorder_codec_fault = true;
        if (audio_recorder_record)
        {
            audio_recorder_capture_fault = true;
        }
        LOG_ERR("Codec cleanup failed: %d; reset required before reuse", ret);
    }
    return ret;
}

static int audio_recorder_check_mic_supply(void)
{
    if (!device_is_ready(audio_recorder_mic_supply))
    {
        LOG_ERR("[REC] microphone LDO2 is not ready; check PMIC initialization");
        return -ENODEV;
    }
    bool enabled = regulator_is_enabled(audio_recorder_mic_supply);
    int32_t voltage = 0;
    int ret = regulator_get_voltage(audio_recorder_mic_supply, &voltage);

    LOG_INF("[REC] microphone LDO2: enabled=%u setting=%d uV readback_ret=%d; TP12 should measure 1.8V",
        enabled, voltage, ret);
    if (ret != 0) return ret;
    return enabled && voltage == 1800000 ? 0 : -EIO;
}

static int audio_recorder_codec_open(void *context, bool record)
{
    (void)context;
    if (audio_recorder_codec != NULL || audio_recorder_codec_fault)
    {
        return -EBUSY;
    }
    int64_t open_begin = k_uptime_get();
    const liot_codec_config_t config = {
        .codecDev = &liot_codecDev_ES8375,
        .mode = record ? LIOT_CODEC_RECORD : LIOT_CODEC_PLAYBACK,
        .sample_rate_hz = AUDIO_RECORDER_RATE,
        .sample_bits = 16,
        .slot_bits = 16,
        .channels = 2,
    };
    const uint8_t volume = e_badge_audio_volume();
    audio_recorder_record = record;
    audio_recorder_tx_accepted = 0;
    audio_recorder_rx_accepted = 0;
    audio_recorder_logged_second = 0;
    audio_recorder_processed_bytes = 0;
    audio_recorder_last_tx_publish = k_uptime_get();
    LOG_INF("[A2] ES8375 mode=%s rate=%u MCLK=%u sample_bits=%u slot_bits=%u channels=%u",
        record ? "capture" : "playback", config.sample_rate_hz, (unsigned int)LIOT_CODEC_PORT_MCLK_HZ,
        config.sample_bits, config.slot_bits, config.channels);
    if (record)
        LOG_INF("[REC] input_slot=%d (-1=auto), gain=%d dB, limit=%us, RAM=%u bytes",
            CONFIG_AUDIO_RECORDER_INPUT_SLOT, CONFIG_AUDIO_RECORDER_MIC_GAIN_DB,
            AUDIO_RECORDER_SECONDS, AUDIO_RECORDER_BUFFER_BYTES);
    else
        LOG_INF("[PLAY] source=Flash clip volume=%u%% expected_DAC21=0x%02x mute_request=%u",
            volume, (191U * volume + 50U) / 100U, (unsigned)(volume == 0));
    const char *stage = "mic_supply";
    int ret = record ? audio_recorder_check_mic_supply() : 0;

    if (ret == 0)
    {
        stage = "init";
        ret = liot_codec_init(&config, &audio_recorder_codec);
    }

    if (ret == 0)
    {
        stage = record ? "mic_gain" : "volume";
        ret = record ? liot_codec_set_mic_gain(audio_recorder_codec, CONFIG_AUDIO_RECORDER_MIC_GAIN_DB)
                     : liot_codec_set_volume(audio_recorder_codec, volume);
    }
    if (ret == 0 && !record)
    {
        stage = "mute_request";
        ret = liot_codec_set_mute(audio_recorder_codec, volume == 0);
    }
    if (ret == 0)
    {
        stage = "stream_start";
        ret = liot_codec_start(audio_recorder_codec);
    }
    if (ret == 0)
    {
        stage = "register_readback";
        ret = audio_recorder_check_codec(record, volume);
    }
    if (ret == 0)
        LOG_INF("[A2] %s ready: register readback passed open_ms=%u", record ? "capture" : "playback",
            (unsigned int)(k_uptime_get() - open_begin));
    else
        LOG_ERR("[A2] %s failed: stage=%s ret=%d", record ? "capture" : "playback", stage, ret);
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    if (record || !audio_recorder_cancelled(NULL)) audio_recorder_snapshot.audio.codec_result = ret;
    k_mutex_unlock(&audio_recorder_state_mutex);
    if (ret != 0)
    {
        (void)audio_recorder_codec_close(NULL);
    }
    return ret;
}

static int audio_recorder_codec_read(void *context, void *pcm, size_t size, size_t *done)
{
    (void)context;
    int ret = liot_codec_read(audio_recorder_codec, pcm, size, done, 1000);

    audio_recorder_rx_accepted += (uint32_t)*done;
    if (ret != 0 || *done != size)
    {
        audio_recorder_capture_fault = true;
        LOG_ERR("[REC] RX transfer: requested=%u completed=%u ret=%d", (unsigned int)size, (unsigned int)*done, ret);
    }
    return ret;
}

static int audio_recorder_codec_write(void *context, const void *pcm, size_t size, size_t *done)
{
    (void)context;
    while (atomic_get(&audio_recorder_paused) && !audio_recorder_cancelled(NULL))
        k_msleep(10);
    if (audio_recorder_cancelled(NULL)) { *done = 0; return -ECANCELED; }
    int ret = liot_codec_write(audio_recorder_codec, pcm, size, done, 1000);

    audio_recorder_tx_accepted += (uint32_t)*done;
    if (ret != 0 || *done != size)
        LOG_ERR("[PLAY] TX transfer: requested=%u completed=%u ret=%d", (unsigned int)size, (unsigned int)*done, ret);
    audio_recorder_publish_tx(ret != 0);
    return ret;
}

static void audio_recorder_worker_sleep(void *context, uint32_t ms)
{
    (void)context;
    k_msleep(ms);
}

static void audio_recorder_progress(void *context, bool record, uint32_t bytes)
{
    (void)context;
    audio_recorder_processed_bytes = bytes;
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    if (record)
    {
        audio_recorder_snapshot.recorded_bytes = bytes;
        audio_recorder_snapshot.phase = audio_recorder_cancelled(NULL)
                                            ? AUDIO_RECORDER_STOPPING : AUDIO_RECORDER_RECORDING;
    }
    else if (!audio_recorder_cancelled(NULL))
    {
        audio_recorder_snapshot.phase = atomic_get(&audio_recorder_paused) ?
            AUDIO_RECORDER_PAUSED : AUDIO_RECORDER_PLAYING;
    }
    k_mutex_unlock(&audio_recorder_state_mutex);
    if (record && bytes == 512U)
    {
        LOG_INF("[REC] first PCM: session=%u start_ms=%u", audio_recorder_active_generation,
            (unsigned int)(k_uptime_get() - audio_recorder_capture_begin_ms));
    }
    uint32_t second = bytes / AUDIO_RECORDER_BYTES_PER_SECOND;
    uint32_t interval = record ? 1U : 2U;

    if (second >= audio_recorder_logged_second + interval)
    {
        audio_recorder_logged_second = second;
        LOG_INF("[%s] session=%u PCM_%s=%u ms bytes=%u", record ? "REC" : "PLAY",
            audio_recorder_active_generation, record ? "recorded" : "queued",
            bytes * 1000U / AUDIO_RECORDER_BYTES_PER_SECOND, bytes);
        if (record)
        {
            uint32_t written = (uint32_t)atomic_get(&audio_recorder_stream_written);
            LOG_INF("[SAVE] streaming: verified=%u backlog=%u", written, bytes - written);
        }
    }
}

static void audio_recorder_capture_slot(void *context, unsigned int slot)
{
    (void)context;
    LOG_INF("[REC] selected I2S input slot=%u; startup warmup excluded from RAM", slot);
}

static int audio_recorder_playback_read(void *context, uint32_t offset, void *data, size_t size)
{
    ARG_UNUSED(context);
    if (audio_recorder_reader.entry.format == AUDIO_RECORDER_FORMAT_OPUS) {
        int ret = audio_recorder_opus_read(&audio_recorder_opus, &audio_recorder_reader, offset, data, size);
        if (!ret) audio_recorder_pcm_update(&audio_recorder_pcm, data, size);
        return ret;
    }
    return audio_recorder_reader_read(&audio_recorder_reader, offset, data, size);
}
static int audio_recorder_prepare_playback(uint32_t id, size_t *size)
{
    int ret = audio_recorder_reader_open(&audio_recorder_storage, id, &audio_recorder_reader);
    if (ret) return ret;
    audio_recorder_pcm_reset(&audio_recorder_pcm);
    uint32_t crc = 0;
    uint8_t block[512];
    *size = audio_recorder_reader.entry.length;
    for (uint32_t offset = 0; offset < *size;) {
        if (audio_recorder_cancelled(NULL)) return -ECANCELED;
        size_t count = MIN(sizeof(block), *size - offset);
        ret = audio_recorder_reader_read(&audio_recorder_reader, offset, block, count);
        if (ret) return ret;
        crc = audio_recorder_crc32(crc, block, count);
        if (audio_recorder_reader.entry.format == AUDIO_RECORDER_FORMAT_PCM)
            audio_recorder_pcm_update(&audio_recorder_pcm, block, count);
        offset += count;
        k_yield();
    }
    if (crc != audio_recorder_reader.entry.crc) return -EBADMSG;
    *size = audio_recorder_reader.entry.pcm_bytes;
    if (audio_recorder_reader.entry.format == AUDIO_RECORDER_FORMAT_OPUS) {
        ret = audio_recorder_opus_validate(&audio_recorder_reader, audio_recorder_cancelled, NULL);
        if (!ret) ret = audio_recorder_opus_start(&audio_recorder_opus,
            audio_recorder_ram + AUDIO_RECORDER_BUFFER_BYTES,
            audio_recorder_workspace_size - AUDIO_RECORDER_BUFFER_BYTES, false);
        if (!ret) ret = audio_recorder_opus_open(&audio_recorder_opus, &audio_recorder_reader);
    }
    return ret;
}

static const struct audio_recorder_session_io audio_recorder_audio_io = {
    .open = audio_recorder_codec_open,
    .close = audio_recorder_codec_close,
    .read = audio_recorder_codec_read,
    .write = audio_recorder_codec_write,
    .cancelled = audio_recorder_cancelled,
    .sleep_ms = audio_recorder_worker_sleep,
    .progress = audio_recorder_progress,
    .capture_slot = audio_recorder_capture_slot,
    .capture_chunk = audio_recorder_capture_chunk,
    .playback_read = audio_recorder_playback_read,
};

static void audio_recorder_saved(uint32_t id, int64_t begin)
{
    for (unsigned int i = 0; i < audio_recorder_storage.count; ++i)
    {
        const struct audio_recorder_entry *entry = &audio_recorder_storage.entries[i];

        if (entry->clip.id == id)
        {
            LOG_INF("[SAVE] committed Opus: id=%u slot=%u bytes=%u CRC32=0x%08x readback=OK finish_ms=%u free_bytes=%u",
                id, entry->slot, entry->length, entry->crc, (unsigned int)(k_uptime_get() - begin),
                audio_recorder_store_free_bytes(&audio_recorder_storage));
            break;
        }
    }
    audio_recorder_cached_bytes = 0;
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    audio_recorder_snapshot.audio.clip_id = id;
    k_mutex_unlock(&audio_recorder_state_mutex);
    audio_recorder_publish_history();
    audio_recorder_publish_phase(AUDIO_RECORDER_IDLE, 0);
    if (!audio_recorder_store_free_bytes(&audio_recorder_storage)) LOG_WRN("[SAVE] recording storage full; delete clips to continue");
}

static void audio_recorder_save_cache(void)
{
    if (audio_recorder_cached_bytes == 0U)
    {
        LOG_INF("[SAVE] empty recording: no Flash write");
        audio_recorder_publish_phase(AUDIO_RECORDER_IDLE, 0);
        return;
    }
    audio_recorder_publish_phase(AUDIO_RECORDER_SAVING, 0);
    int64_t begin = k_uptime_get();
    LOG_INF("[SAVE] begin: bytes=%u audio_ms=%u", (unsigned int)audio_recorder_cached_bytes,
        (unsigned int)(audio_recorder_cached_bytes * 1000U / AUDIO_RECORDER_BYTES_PER_SECOND));
    uint32_t id;
    /* Verified prefix stays in Flash; retry only the retained ring tail. */
    atomic_set(&audio_recorder_stream_error, 0);
    audio_recorder_profile_active = true;
    k_sem_give(&audio_recorder_stream_start);
    int ret = audio_recorder_stream_end();
    if (!ret) ret = audio_recorder_store_finish_opus(&audio_recorder_storage, audio_recorder_cached_bytes, &id);
    if (ret == 0)
    {
        audio_recorder_saved(id, begin);
    }
    else
    {
        LOG_ERR("[SAVE] failed: ret=%d bytes=%u elapsed_ms=%u pending_slot=%d; Flash prefix + RAM tail retained for Retry",
            ret, (unsigned int)audio_recorder_cached_bytes, (unsigned int)(k_uptime_get() - begin),
            audio_recorder_storage.pending_slot);
        audio_recorder_publish_phase(AUDIO_RECORDER_SAVE_ERROR, ret);
    }
}

static void audio_recorder_record_stream(uint32_t generation)
{
    int64_t begin = k_uptime_get();
    audio_recorder_cached_bytes = 0;
    audio_recorder_capture_fault = false;
    audio_recorder_capture_begin_ms = begin;
    LOG_INF("[REC] begin: session=%u; capture starts without waiting for Flash preparation", generation);
    /* The ring holds only unverified PCM. Verified blocks are reusable; no
     * full-recording allocation or clearing is needed. */
    int ret = audio_recorder_opus_start(&audio_recorder_opus,
        audio_recorder_ram + AUDIO_RECORDER_BUFFER_BYTES,
        audio_recorder_workspace_size - AUDIO_RECORDER_BUFFER_BYTES, true);
    if (ret) {
        LOG_ERR("[REC] Opus workspace/init failed: %d", ret);
        audio_recorder_publish_phase(AUDIO_RECORDER_ERROR, ret);
        return;
    }
    audio_recorder_opus.clock_us = audio_recorder_clock_us;
    LOG_INF("[REC] Opus: 8000Hz mono 20ms CBR=16000 complexity=%u workspace=%u delay=%u samples priorities: capture=4 writer=5 UI=9",
        AUDIO_RECORDER_OPUS_COMPLEXITY, (unsigned)audio_recorder_opus_workspace_bytes(), audio_recorder_opus.lookahead);
    uint32_t limit = audio_recorder_opus_capture_budget(
        audio_recorder_store_payload_capacity(&audio_recorder_storage), audio_recorder_opus.lookahead);
    if (!limit) {
        audio_recorder_publish_history();
        audio_recorder_publish_phase(AUDIO_RECORDER_IDLE, 0);
        return;
    }
    struct audio_recorder_session_io capture_io = audio_recorder_audio_io;
    capture_io.max_pcm_bytes = limit;
    LOG_INF("[REC] admitted PCM=%u bytes (%u ms), capacity limited=%u", limit,
        limit * 1000U / AUDIO_RECORDER_BYTES_PER_SECOND, limit < AUDIO_RECORDER_PCM_BYTES);
    audio_recorder_stream_begin();
    ret = audio_recorder_capture_stream(&capture_io,
                                 CONFIG_AUDIO_RECORDER_INPUT_SLOT, &audio_recorder_cached_bytes);
    /* The callback can reject the final block on a storage error. Only the
     * published prefix is owned and recoverable. */
    audio_recorder_cached_bytes = (uint32_t)atomic_get(&audio_recorder_stream_available);
    audio_recorder_publish_phase(AUDIO_RECORDER_STOPPING, 0);
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    audio_recorder_snapshot.capture_warning = ret != 0 && audio_recorder_cached_bytes ? ret : 0;
    k_mutex_unlock(&audio_recorder_state_mutex);
    if (ret && audio_recorder_cached_bytes) LOG_WRN("[REC] capture interrupted stage=%s ret=%d; drain/save accepted PCM=%u, enqueue_max_us=%u",
        audio_recorder_capture_fault ? "RX/close" : "ring/writer", ret,
        (unsigned)audio_recorder_cached_bytes, audio_recorder_push_wait_max);
    if (audio_recorder_cached_bytes != 0U)
    {
        audio_recorder_publish_pcm(AUDIO_RECORDER_AUDIO_CAPTURE, 0, audio_recorder_cached_bytes);
    }
    int64_t tail_begin = k_uptime_get();
    uint32_t queued = (uint32_t)atomic_get(&audio_recorder_stream_available) -
                      (uint32_t)atomic_get(&audio_recorder_stream_written);
    int storage_error = audio_recorder_stream_end();
    uint32_t written = (uint32_t)atomic_get(&audio_recorder_stream_written);

    /* A capture error does not invalidate the already accepted PCM prefix.
     * Only an unhealthy encoder cannot finish this stream safely. */
    if (audio_recorder_opus.failed)
    {
        if (!ret) ret = storage_error ? storage_error : -EIO;
        audio_recorder_store_abort(&audio_recorder_storage);
        LOG_ERR("[REC] failed: session=%u ret=%d; incomplete audio not committed", generation, ret);
        audio_recorder_cached_bytes = 0;
        audio_recorder_publish_history();
        audio_recorder_publish_phase(AUDIO_RECORDER_ERROR, ret);
        return;
    }
    if (storage_error == 0 && written != audio_recorder_cached_bytes)
    {
        storage_error = -EIO;
        LOG_ERR("[SAVE] stream length mismatch: verified=%u RAM=%u", written,
            (unsigned int)audio_recorder_cached_bytes);
    }
    if (storage_error != 0)
    {
        if (!audio_recorder_cached_bytes) {
            audio_recorder_store_abort(&audio_recorder_storage);
            audio_recorder_publish_history();
            audio_recorder_publish_phase(AUDIO_RECORDER_ERROR, storage_error);
            return;
        }
        LOG_ERR("[SAVE] stream failed: ret=%d verified=%u tail=%u retained for Retry", storage_error,
            written, (unsigned int)audio_recorder_cached_bytes - written);
        audio_recorder_publish_history();
        audio_recorder_publish_phase(AUDIO_RECORDER_SAVE_ERROR, storage_error);
        return;
    }
    if (audio_recorder_cached_bytes == 0U)
    {
        audio_recorder_store_abort(&audio_recorder_storage);
        audio_recorder_publish_history();
        audio_recorder_publish_phase(ret ? AUDIO_RECORDER_ERROR : AUDIO_RECORDER_IDLE, ret);
        return;
    }
    LOG_INF("[REC] end: session=%u reason=%s bytes=%u wall_ms=%u tail_bytes=%u queue_peak=%u/%u", generation,
        ret ? "capture_interrupted" : audio_recorder_cached_bytes >= limit ?
            (limit < AUDIO_RECORDER_PCM_BYTES ? "storage_full" : "60s_limit") : "user_stop",
        (unsigned int)audio_recorder_cached_bytes, (unsigned int)(k_uptime_get() - begin), queued, audio_recorder_queue_peak, AUDIO_RECORDER_BUFFER_BYTES);
    uint32_t id;
    ret = audio_recorder_store_finish_opus(&audio_recorder_storage, audio_recorder_cached_bytes, &id);
    if (ret == 0)
    {
        audio_recorder_saved(id, tail_begin);
    }
    else
    {
        LOG_ERR("[SAVE] commit failed: ret=%d; verified payload retained for Retry", ret);
        audio_recorder_publish_phase(AUDIO_RECORDER_SAVE_ERROR, ret);
    }
}

static void audio_recorder_worker(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    k_sem_take(&audio_recorder_boot, K_FOREVER);
    enum audio_recorder_storage_stage stage;
    struct audio_recorder_flash_probe probe = {0};
    int ret = audio_recorder_storage_init(&stage, &probe);

    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    audio_recorder_snapshot.ready = ret == 0;
    audio_recorder_snapshot.storage_error_stage = ret == 0 ? AUDIO_RECORDER_STORAGE_NONE : stage;
    audio_recorder_snapshot.flash_probe = probe;
    k_mutex_unlock(&audio_recorder_state_mutex);
    if (ret == 0)
    {
        audio_recorder_publish_history();
    }
    else
    {
        LOG_ERR("Recorder Flash init failed: stage=%u error=%d", (unsigned int)stage, ret);
    }
    audio_recorder_publish_phase(ret == 0 ? AUDIO_RECORDER_IDLE : AUDIO_RECORDER_ERROR, ret);
    bool idle_prepare_failed = false;
    for (;;)
    {
        struct audio_recorder_command command;

        /* One small Flash operation between command polls. Start/play/delete
         * never sit behind a whole-slot scan or a 64-sector erase loop. */
        k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
        bool prepare_idle = atomic_get(&audio_recorder_idle_prepare_allowed) && audio_recorder_snapshot.ready &&
                            audio_recorder_snapshot.phase == AUDIO_RECORDER_IDLE &&
                            audio_recorder_cached_bytes == 0U && !idle_prepare_failed &&
                            audio_recorder_storage.prepared_slot < 0 &&
                            audio_recorder_store_free_bytes(&audio_recorder_storage) > 0U;
        k_mutex_unlock(&audio_recorder_state_mutex);
        ret = k_msgq_get(&audio_recorder_commands, &command, prepare_idle ? K_NO_WAIT : K_MSEC(100));
        if (ret != 0)
        {
            if (!prepare_idle)
            {
                continue;
            }
            uint32_t free_before = audio_recorder_store_free_bytes(&audio_recorder_storage);
            ret = audio_recorder_store_prepare_next(&audio_recorder_storage);
            if (free_before != audio_recorder_store_free_bytes(&audio_recorder_storage))
            {
                audio_recorder_publish_history();
            }
            if (ret == 0)
            {
                LOG_INF("[SAVE] idle slot=%d prepared; Start skips whole-slot preparation",
                    audio_recorder_storage.prepared_slot);
            }
            else if (ret != -EAGAIN)
            {
                idle_prepare_failed = true;
                LOG_WRN("[SAVE] idle preparation deferred: %d", ret);
            }
            continue;
        }
        if (command.operation == AUDIO_RECORDER_COMMAND_SHUTDOWN)
        {
            /* All earlier work has returned, including the Opus writer join,
             * commit, deletion, cleanup and idle sector preparation. */
            k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
            bool retry = audio_recorder_snapshot.phase == AUDIO_RECORDER_SAVE_ERROR;
            k_mutex_unlock(&audio_recorder_state_mutex);
            k_sem_give(&audio_recorder_drained);
            if (!retry)
            {
                return;
            }
            continue;
        }
        idle_prepare_failed = false;
        audio_recorder_active_generation = command.generation;
        if (audio_recorder_cancelled(NULL))
        {
            goto next_command;
        }
        int64_t command_begin = k_uptime_get();
        audio_recorder_processed_bytes = 0;
        if (command.operation == AUDIO_RECORDER_COMMAND_RECORD)
        {
            audio_recorder_record_stream(command.generation);
        }
        else if (command.operation == AUDIO_RECORDER_COMMAND_SAVE)
        {
            audio_recorder_save_cache();
        }
        else if (command.operation == AUDIO_RECORDER_COMMAND_CLEAN)
        {
            LOG_WRN("[SPACE] user confirmed cleanup of unrecognized blocks in first 1 MiB only");
            ret = audio_recorder_store_reclaim_unknown(&audio_recorder_storage);
            audio_recorder_publish_history();
            audio_recorder_publish_phase(ret == 0 ? AUDIO_RECORDER_IDLE : AUDIO_RECORDER_CLEAN_ERROR, ret);
        }
        else if (command.operation == AUDIO_RECORDER_COMMAND_DELETE)
        {
            ret = audio_recorder_store_delete(&audio_recorder_storage, command.id);
            audio_recorder_publish_history();
            if (ret != 0)
            {
                LOG_ERR("Delete recording %u failed: %d", command.id, ret);
            }
            else
            {
                LOG_INF("Deleted recording %u; slot available for reuse", command.id);
            }
            audio_recorder_publish_phase(ret == 0 ? AUDIO_RECORDER_IDLE : AUDIO_RECORDER_DELETE_ERROR, ret);
        }
        else
        {
            size_t bytes = 0;
            LOG_INF("[PLAY] begin: session=%u source=Flash id=%u", command.generation, command.id);
            atomic_clear(&audio_recorder_paused);
            ret = audio_recorder_prepare_playback(command.id, &bytes);
            if (ret == 0)
            {
                for (unsigned int i = 0; i < audio_recorder_storage.count; ++i)
                {
                    const struct audio_recorder_entry *entry = &audio_recorder_storage.entries[i];

                    if (entry->clip.id == command.id)
                    {
                        LOG_INF("[PLAY] loaded: id=%u slot=%u bytes=%u CRC32=0x%08x verified=OK",
                            command.id, entry->slot, (unsigned int)bytes, entry->crc);
                        break;
                    }
                }
                if (audio_recorder_reader.entry.format == AUDIO_RECORDER_FORMAT_PCM)
                    audio_recorder_publish_pcm(AUDIO_RECORDER_AUDIO_CLIP, command.id, bytes);
                ret = audio_recorder_playback_stream(&audio_recorder_audio_io, bytes);
                if (audio_recorder_reader.entry.format == AUDIO_RECORDER_FORMAT_OPUS)
                    audio_recorder_publish_pcm(AUDIO_RECORDER_AUDIO_CLIP, command.id, audio_recorder_processed_bytes);
            }
            /* ECANCELED is normal when Stop/Back/new selection invalidates
             * this generation. A transport cancellation without that signal
             * is still an error. Do not display normal stops as -140. */
            if (ret == -ECANCELED && audio_recorder_cancelled(NULL)) ret = 0;
            if (ret != 0)
            {
                LOG_ERR("[PLAY] failed: session=%u id=%u ret=%d", command.generation, command.id, ret);
            }
            LOG_INF("[PLAY] end: session=%u reason=%s PCM_queued=%u/%u wall_ms=%u ret=%d",
                command.generation, ret != 0 ? "error" : audio_recorder_cancelled(NULL) ? "cancelled" : "complete",
                audio_recorder_processed_bytes, (unsigned int)bytes,
                (unsigned int)(k_uptime_get() - command_begin), ret);
            k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
            if (k_msgq_num_used_get(&audio_recorder_commands) == 0U)
            {
                audio_recorder_snapshot.playing_id = 0;
                audio_recorder_snapshot.phase = ret == 0 ? AUDIO_RECORDER_IDLE : AUDIO_RECORDER_ERROR;
                audio_recorder_snapshot.error = ret;
            }
            if (audio_recorder_codec_fault)
            {
                audio_recorder_snapshot.ready = false;
            }
            k_mutex_unlock(&audio_recorder_state_mutex);
        }
        continue;
next_command:
        k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
        if (k_msgq_num_used_get(&audio_recorder_commands) == 0U)
        {
            audio_recorder_snapshot.phase = AUDIO_RECORDER_IDLE;
            audio_recorder_snapshot.playing_id = 0;
        }
        k_mutex_unlock(&audio_recorder_state_mutex);
    }
}
K_THREAD_DEFINE(audio_recorder_worker_thread, 8192, audio_recorder_worker, NULL, NULL, NULL, 4, 0, 0);

static int audio_recorder_request_start(void *context)
{
    (void)context;
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    int ret = -EBUSY;

    if (audio_recorder_state_can_start(&audio_recorder_snapshot))
    {
        struct audio_recorder_command command = {
            .operation = AUDIO_RECORDER_COMMAND_RECORD,
            .generation = (uint32_t)atomic_inc(&audio_recorder_generation) + 1U,
        };

        ret = k_msgq_put(&audio_recorder_commands, &command, K_NO_WAIT);
        if (ret == 0)
        {
            audio_recorder_snapshot.phase = AUDIO_RECORDER_STARTING;
            audio_recorder_snapshot.recorded_bytes = 0;
            audio_recorder_snapshot.capture_warning = 0;
            audio_recorder_snapshot.playing_id = 0;
            audio_recorder_snapshot.error = 0;
            audio_recorder_snapshot.audio = (struct audio_recorder_audio_diagnostic){.source = AUDIO_RECORDER_AUDIO_CAPTURE};
        }
    }
    k_mutex_unlock(&audio_recorder_state_mutex);
    return ret;
}

static int audio_recorder_request_stop(void *context)
{
    (void)context;
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    int ret = -EBUSY;
    uint32_t bytes = audio_recorder_snapshot.recorded_bytes;

    if (audio_recorder_snapshot.phase == AUDIO_RECORDER_RECORDING ||
        audio_recorder_snapshot.phase == AUDIO_RECORDER_STARTING)
    {
        atomic_inc(&audio_recorder_generation);
        audio_recorder_snapshot.phase = AUDIO_RECORDER_STOPPING;
        ret = 0;
    }
    k_mutex_unlock(&audio_recorder_state_mutex);
    if (ret == 0)
        LOG_INF("[REC] user requested stop: bytes=%u audio_ms=%u", bytes,
            bytes * 1000U / AUDIO_RECORDER_BYTES_PER_SECOND);
    return ret;
}

static int audio_recorder_request_save(void *context)
{
    (void)context;
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    int ret = -EBUSY;

    if (audio_recorder_snapshot.phase == AUDIO_RECORDER_SAVE_ERROR)
    {
        struct audio_recorder_command command = {
            .operation = AUDIO_RECORDER_COMMAND_SAVE,
            .generation = (uint32_t)atomic_inc(&audio_recorder_generation) + 1U,
        };

        ret = k_msgq_put(&audio_recorder_commands, &command, K_NO_WAIT);
        if (ret == 0)
        {
            audio_recorder_snapshot.phase = AUDIO_RECORDER_SAVING;
            audio_recorder_snapshot.error = 0;
        }
    }
    k_mutex_unlock(&audio_recorder_state_mutex);
    return ret;
}

static int audio_recorder_request_play(void *context, uint32_t id)
{
    (void)context;
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    int ret = -EBUSY;
    bool found = false;

    for (unsigned int i = 0; i < audio_recorder_snapshot.count; ++i)
    {
        found |= audio_recorder_snapshot.clips[i].id == id;
    }
    if (found && audio_recorder_state_can_browse(&audio_recorder_snapshot))
    {
        struct audio_recorder_command command = {
            .operation = AUDIO_RECORDER_COMMAND_PLAY,
            .id = id,
            .generation = (uint32_t)atomic_inc(&audio_recorder_generation) + 1U,
        };

        k_msgq_purge(&audio_recorder_commands); /* Newest selection replaces a queued selection. */
        ret = k_msgq_put(&audio_recorder_commands, &command, K_NO_WAIT);
        if (ret == 0)
        {
            audio_recorder_snapshot.phase = AUDIO_RECORDER_LOADING;
            audio_recorder_snapshot.playing_id = id;
            audio_recorder_snapshot.error = 0;
            audio_recorder_snapshot.audio = (struct audio_recorder_audio_diagnostic){
                .source = AUDIO_RECORDER_AUDIO_CLIP,
                .clip_id = id, .codec_result = -EAGAIN};
        }
    }
    k_mutex_unlock(&audio_recorder_state_mutex);
    return ret;
}

static int audio_recorder_request_pause_play(void *context)
{
    ARG_UNUSED(context);
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    int ret = -EBUSY;
    if (audio_recorder_snapshot.phase == AUDIO_RECORDER_PLAYING ||
        audio_recorder_snapshot.phase == AUDIO_RECORDER_PAUSED) {
        bool paused = !atomic_get(&audio_recorder_paused);
        atomic_set(&audio_recorder_paused, paused);
        audio_recorder_snapshot.phase = paused ? AUDIO_RECORDER_PAUSED : AUDIO_RECORDER_PLAYING;
        ret = 0;
    }
    k_mutex_unlock(&audio_recorder_state_mutex);
    return ret;
}
static int audio_recorder_request_stop_play(void *context)
{
    (void)context;
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    int ret = 0;

    if (audio_recorder_snapshot.phase == AUDIO_RECORDER_LOADING ||
        audio_recorder_snapshot.phase == AUDIO_RECORDER_PLAYING ||
        audio_recorder_snapshot.phase == AUDIO_RECORDER_PAUSED ||
        (audio_recorder_snapshot.phase == AUDIO_RECORDER_STOPPING && audio_recorder_snapshot.playing_id != 0U))
    {
        atomic_inc(&audio_recorder_generation);
        k_msgq_purge(&audio_recorder_commands);
        audio_recorder_snapshot.phase = AUDIO_RECORDER_STOPPING;
    }
    else if (audio_recorder_snapshot.phase != AUDIO_RECORDER_IDLE &&
             audio_recorder_snapshot.phase != AUDIO_RECORDER_ERROR &&
             audio_recorder_snapshot.phase != AUDIO_RECORDER_DELETE_ERROR &&
             audio_recorder_snapshot.phase != AUDIO_RECORDER_CLEAN_ERROR)
    {
        ret = -EBUSY;
    }
    k_mutex_unlock(&audio_recorder_state_mutex);
    return ret;
}

static int audio_recorder_request_delete(void *context, uint32_t id)
{
    (void)context;
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    int ret = -EBUSY;
    bool found = false;

    for (unsigned int i = 0; i < audio_recorder_snapshot.count; ++i)
    {
        found |= audio_recorder_snapshot.clips[i].id == id;
    }
    if (audio_recorder_state_can_browse(&audio_recorder_snapshot))
    {
        ret = -ENOENT;
        if (found)
        {
            struct audio_recorder_command command = {
                .operation = AUDIO_RECORDER_COMMAND_DELETE,
                .id = id,
                .generation = (uint32_t)atomic_inc(&audio_recorder_generation) + 1U,
            };

            /* One worker owns audio and Flash. Cancel/close any current player
             * before it can execute deletion; discard queued playback choices. */
            k_msgq_purge(&audio_recorder_commands);
            ret = k_msgq_put(&audio_recorder_commands, &command, K_NO_WAIT);
            if (ret == 0)
            {
                audio_recorder_snapshot.phase = AUDIO_RECORDER_DELETING;
                audio_recorder_snapshot.playing_id = 0;
                audio_recorder_snapshot.error = 0;
            }
        }
    }
    k_mutex_unlock(&audio_recorder_state_mutex);
    return ret;
}

static int audio_recorder_request_clean(void *context)
{
    ARG_UNUSED(context);
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    int ret = -EBUSY;
    if (audio_recorder_state_can_browse(&audio_recorder_snapshot) && audio_recorder_snapshot.protected_bytes) {
        struct audio_recorder_command command = {
            .operation = AUDIO_RECORDER_COMMAND_CLEAN,
            .generation = (uint32_t)atomic_inc(&audio_recorder_generation) + 1U,
        };
        k_msgq_purge(&audio_recorder_commands);
        ret = k_msgq_put(&audio_recorder_commands, &command, K_NO_WAIT);
        if (!ret) {
            audio_recorder_snapshot.phase = AUDIO_RECORDER_CLEANING;
            audio_recorder_snapshot.playing_id = 0;
            audio_recorder_snapshot.error = 0;
        }
    }
    k_mutex_unlock(&audio_recorder_state_mutex);
    return ret;
}

int audio_recorder_service_init_with_buffer(void *buffer, size_t bytes)
{
#ifdef AUDIO_RECORDER_EXTERNAL_BUFFER
    if (!buffer || (uintptr_t)buffer % 16U ||
        bytes < AUDIO_RECORDER_BUFFER_BYTES + audio_recorder_opus_workspace_bytes()) return -EINVAL;
    audio_recorder_ram = buffer;
    audio_recorder_workspace_size = bytes;
#else
    ARG_UNUSED(buffer); ARG_UNUSED(bytes);
#endif
    k_sem_give(&audio_recorder_boot);
    return 0;
}
void audio_recorder_service_init(void)
{
    (void)audio_recorder_service_init_with_buffer(NULL, 0);
}

void audio_recorder_service_snapshot(struct audio_recorder_state *state)
{
    k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
    *state = audio_recorder_snapshot;
    k_mutex_unlock(&audio_recorder_state_mutex);
}

const struct audio_recorder_actions *audio_recorder_service_actions(void)
{
    static const struct audio_recorder_actions actions = {
        .start = audio_recorder_request_start,
        .stop = audio_recorder_request_stop,
        .retry_save = audio_recorder_request_save,
        .play = audio_recorder_request_play,
        .stop_play = audio_recorder_request_stop_play,
        .pause_play = audio_recorder_request_pause_play,
        .delete_clip = audio_recorder_request_delete,
        .reclaim_unknown = audio_recorder_request_clean,
    };

    return &actions;
}

void audio_recorder_service_idle_prepare(bool allowed)
{
    atomic_set(&audio_recorder_idle_prepare_allowed, allowed);
}

int audio_recorder_service_shutdown(void)
{
#ifdef AUDIO_RECORDER_EXTERNAL_BUFFER
    if (!audio_recorder_ram)
    {
        return 0; /* Initialization failed before the worker was started. */
    }
#endif
    audio_recorder_service_idle_prepare(false);
    (void)audio_recorder_request_stop(NULL);
    (void)audio_recorder_request_stop_play(NULL);
    const struct audio_recorder_command drain = {.operation = AUDIO_RECORDER_COMMAND_SHUTDOWN};
    int ret = k_msgq_put(&audio_recorder_commands, &drain, K_FOREVER);
    if (!ret)
    {
        k_sem_take(&audio_recorder_drained, K_FOREVER);
        k_mutex_lock(&audio_recorder_state_mutex, K_FOREVER);
        ret = audio_recorder_snapshot.phase == AUDIO_RECORDER_SAVE_ERROR ? -EIO : 0;
        k_mutex_unlock(&audio_recorder_state_mutex);
    }
    return ret;
}
