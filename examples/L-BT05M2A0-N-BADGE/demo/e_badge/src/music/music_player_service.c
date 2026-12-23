#include "music_player_service.h"
#include "e_badge_audio.h"
#include "music_player_store.h"
#include "music_player_mp3.h"
#include "liot_codecDev.h"
#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(music_player, LOG_LEVEL_INF);
LIOT_ADD_CODEC(liot_codecDev_ES8375);

struct import_request {
    const uint8_t *data;
    size_t size;
    int result;
    uint32_t arg, extra;
    struct k_sem done;
};
struct command { enum music_player_command op; struct import_request *request; };
K_MSGQ_DEFINE(commands, sizeof(struct command), 8, 4);
K_MUTEX_DEFINE(state_lock);
static struct music_player_state state = {.phase=MUSIC_LOADING};
static const struct flash_area *area;
static struct music_player_store store;
static struct mp3_decoder *decoder;
static liot_codec_handle_t codec;
static bool codec_fault, playing, draining, paused, workspace_held;
static struct music_player_platform platform;
static int acquire_workspace(void)
{
    if (workspace_held || !platform.acquire) return 0;
    int ret = platform.acquire(platform.context);
    if (!ret) workspace_held = true;
    return ret;
}
static void release_workspace(void)
{
    if (workspace_held) { platform.release(platform.context); workspace_held = false; }
}
static unsigned int silence_left;
static int64_t drain_deadline;
static uint8_t tx[1024];
static size_t tx_used;
static uint32_t submitted, play_started;
static int64_t import_activity;
static atomic_t shutdown_pending;

void music_player_service_snapshot(struct music_player_state *out)
{
    k_mutex_lock(&state_lock, K_FOREVER);
    *out = state;
    k_mutex_unlock(&state_lock);
}
static void publish(enum music_player_phase phase, int error)
{
    k_mutex_lock(&state_lock, K_FOREVER);
    state.phase = phase;
    state.error = error;
    state.owned = store.owned;
    state.ready = store.committed && !codec_fault;
    state.duration_ms = store.committed ? (uint32_t)((uint64_t)store.song.samples * 1000 / MUSIC_PLAYER_RATE) : 0;
    k_mutex_unlock(&state_lock);
    if (error) LOG_ERR("phase=%u error=%d", phase, error);
}
static void progress(void *unused, uint32_t done, uint32_t total)
{
    ARG_UNUSED(unused);
    k_mutex_lock(&state_lock, K_FOREVER);
    state.progress = (uint64_t)done * 100 / total;
    k_mutex_unlock(&state_lock);
}
static int read_flash(void *ctx, uint32_t offset, void *data, size_t n)
{ ARG_UNUSED(ctx); return flash_area_read(area, offset, data, n); }
static int write_flash(void *ctx, uint32_t offset, const void *data, size_t n)
{ ARG_UNUSED(ctx); return flash_area_write(area, offset, data, n); }
static int erase_flash(void *ctx, uint32_t offset, size_t n)
{ ARG_UNUSED(ctx); return flash_area_erase(area, offset, n); }

static int close_audio(void)
{
    playing = draining = paused = false;
    if (decoder) { mp3_decoder_close(decoder); decoder = NULL; }
    if (!codec) { if (!codec_fault) release_workspace(); return codec_fault ? -EIO : 0; }
    int ret = liot_codec_stop(codec);
    int closed = liot_codec_close(codec);
    if (!closed) codec = NULL;
    if (ret || closed) codec_fault = true;
    if (!codec_fault) release_workspace();
    return ret ? ret : closed;
}
static int send_block(void)
{
    size_t done = 0;
    int ret = liot_codec_write(codec, tx, sizeof(tx), &done, 250);
    if (ret || done != sizeof(tx)) {
        LOG_ERR("[PLAY] PCM TX failed: ret=%d accepted=%u/%u", ret, (unsigned)done, (unsigned)sizeof(tx));
        return ret ? ret : -EIO;
    }
    tx_used = 0;
    return 0;
}
static int start_audio(void)
{
    if (!store.committed || codec_fault || codec) return -ENODEV;
    int ret = acquire_workspace();
    if (ret) return ret;
    ret = mp3_decoder_open(&decoder, music_player_store_read, &store, store.song.length);
    /* Decode before powering the output, so invalid data never starts a stream. */
    const uint8_t *pcm;
    size_t count;
    if (!ret) {
        ret = mp3_decoder_next(decoder, &pcm, &count);
        if (ret == 0) ret = -EBADMSG;
        else if (ret == 1) ret = 0;
    }
    const liot_codec_config_t config = {
        .codecDev=&liot_codecDev_ES8375, .mode=LIOT_CODEC_PLAYBACK,
        .sample_rate_hz=MUSIC_PLAYER_RATE, .sample_bits=16, .slot_bits=16, .channels=2,
    };
    if (!ret) ret = liot_codec_init(&config, &codec);
    const uint8_t volume = e_badge_audio_volume();
    if (!ret) ret = liot_codec_set_volume(codec, volume);
    if (!ret) ret = liot_codec_set_mute(codec, volume == 0);
    if (!ret) ret = liot_codec_start(codec);
    tx_used = 0;
    submitted = 0;
    if (!ret) {
        for (size_t i=0; i<count && !ret; ++i) {
            memcpy(tx+tx_used, pcm+i*2, 2);
            memcpy(tx+tx_used+2, pcm+i*2, 2);
            tx_used += 4;
            if (tx_used == sizeof(tx)) ret = send_block();
        }
        submitted = count;
    }
    if (ret) { (void)close_audio(); return ret; }
    play_started = k_uptime_get_32();
    playing = true;
    k_mutex_lock(&state_lock, K_FOREVER);
    state.elapsed_ms = 0;
    k_mutex_unlock(&state_lock);
    publish(MUSIC_PLAYING, 0);
    LOG_INF("Play Flash MP3: bytes=%u samples=%u rate=8000 mono volume=%u%%",
            store.song.length, store.song.samples, (unsigned)volume);
    return 0;
}
static void play_frame(void)
{
    const uint8_t *pcm;
    size_t count;
    int ret = 0;
    if (draining) {
        /* Drain incrementally so Stop/import commands remain responsive. */
        if (silence_left) {
            ret = send_block();
            if (!--silence_left) drain_deadline = k_uptime_get()+400;
            if (!ret) return;
        } else if (k_uptime_get() < drain_deadline) {
            k_msleep(5);
            return;
        } else {
            if (submitted != store.song.samples) ret = -EBADMSG;
            k_mutex_lock(&state_lock, K_FOREVER);
            state.elapsed_ms = state.duration_ms;
            k_mutex_unlock(&state_lock);
            LOG_INF("Play complete: decoded samples=%u error=%d", submitted, ret);
        }
    } else {
        ret = mp3_decoder_next(decoder, &pcm, &count);
        if (ret < 0) LOG_ERR("MP3 decode failed: ret=%d", ret);
        if (ret == 1) {
            ret = 0;
            for (size_t i=0; i<count && !ret; ++i) {
                memcpy(tx+tx_used, pcm+i*2, 2);
                memcpy(tx+tx_used+2, pcm+i*2, 2);
                tx_used += 4;
                if (tx_used == sizeof(tx)) ret = send_block();
            }
            submitted += count;
            uint32_t elapsed = k_uptime_get_32() - play_started;
            uint32_t decoded_ms = (uint64_t)submitted * 1000 / MUSIC_PLAYER_RATE;
            k_mutex_lock(&state_lock, K_FOREVER);
            state.elapsed_ms = MIN(elapsed, MIN(decoded_ms, state.duration_ms));
            k_mutex_unlock(&state_lock);
            if (!ret) return;
        } else if (!ret) {
            /* stop() drops queued PCM. Pad once and clock silence through
             * the bounded software/DMA queues before stopping the output. */
            if (tx_used) {
                memset(tx+tx_used, 0, sizeof(tx)-tx_used);
                ret = send_block();
            }
            memset(tx, 0, sizeof(tx));
            if (!ret) { draining=true; silence_left=16; return; }
        }
    }
    int closed = close_audio();
    if (!ret) ret = closed;
    if (!ret && state.repeat) { ret = start_audio(); if (!ret) return; }
    publish(ret ? MUSIC_ERROR : MUSIC_READY, ret);
}
static int validate_song(void)
{
    uint32_t samples;
    bool held = workspace_held;
    int ret = acquire_workspace();
    if (ret) return ret;
    ret = music_player_mp3_probe(music_player_store_read, &store, store.song.length, &samples);
    if (!ret && samples != store.song.samples) ret = -EBADMSG;
    if (!held) release_workspace();
    return ret;
}
static int handle(struct command *cmd)
{
    struct import_request *r = cmd->request;
    const uint8_t *p = r ? r->data : NULL;
    size_t n = r ? r->size : 0;
    int ret = 0;
    if (cmd->op == MUSIC_INFO) {
        if (n) return -EINVAL;
        r->arg = MUSIC_PLAYER_FLASH_BYTES - MUSIC_PLAYER_SECTOR;
        r->extra = (store.owned ? 1U : 0U) | (store.committed ? 2U : 0U);
        return area ? 0 : -ENODEV;
    }
    if (!area) return -ENODEV;
    if (cmd->op == MUSIC_LOOP) {
        if (n) return -EINVAL;
        k_mutex_lock(&state_lock, K_FOREVER);
        state.repeat = !state.repeat;
        k_mutex_unlock(&state_lock);
        return 0;
    }
    if (cmd->op == MUSIC_PAUSE && (playing || paused)) {
        if (n) return -EINVAL;
        paused = !paused;
        playing = !paused;
        if (playing) play_started = k_uptime_get_32() - state.elapsed_ms;
        publish(paused ? MUSIC_PAUSED : MUSIC_PLAYING, 0);
        return 0;
    }
    if (cmd->op == MUSIC_PAUSE) cmd->op = MUSIC_PLAY;
    if (cmd->op == MUSIC_BEGIN) {
        if (n != 16 || (sys_get_le32(p+12) & ~3U)) return -EINVAL;
        struct music_player_song song = {sys_get_le32(p),sys_get_le32(p+4),sys_get_le32(p+8)};
        /* Reject foreign content BEFORE stopping audio or erasing anything. */
        if (!store.owned && !(sys_get_le32(p+12)&1U)) return -EACCES;
        if (platform.can_import) {
            ret = platform.can_import(platform.context, sys_get_le32(p+12));
            if (ret) return ret;
        }
        ret = close_audio();
        if (!ret) ret = acquire_workspace();
        if (!ret) {
            publish(MUSIC_IMPORTING, 0);
            ret = music_player_store_begin(&store, &song, (sys_get_le32(p+12)&1U)!=0);
        }
        import_activity = k_uptime_get();
        if (!ret) LOG_INF("Import begin: %u bytes CRC=%08x samples=%u",song.length,song.crc,song.samples);
    } else if (cmd->op == MUSIC_DATA) {
        if (n <= 4 || n > 516) return -EINVAL;
        ret = music_player_store_append(&store, sys_get_le32(p), p+4, n-4);
        import_activity = k_uptime_get();
        if (!ret) {
            progress(NULL, store.cursor, store.song.length);
            r->arg = store.cursor;
        }
    } else if (cmd->op == MUSIC_END) {
        if (n || !store.active || store.cursor != store.song.length) return -EPIPE;
        ret = validate_song();
        if (!ret) ret = music_player_store_finish(&store);
        if (ret) music_player_store_abort(&store);
        LOG_INF("Import end: verified=%u error=%d", store.committed, ret);
    } else if (cmd->op == MUSIC_ABORT) {
        if (n) return -EINVAL;
        if (!store.active) return 0;
        music_player_store_abort(&store);
    } else {
        if (n) return -EINVAL;
        if (store.active) return -EBUSY;
        bool stop = cmd->op == MUSIC_STOP || (cmd->op == MUSIC_TOGGLE && playing);
        if (cmd->op != MUSIC_PLAY && cmd->op != MUSIC_STOP && cmd->op != MUSIC_TOGGLE && cmd->op != MUSIC_RESTART)
            return -ENOTSUP;
        if (playing && cmd->op == MUSIC_PLAY) return 0;
        ret = close_audio();
        if (!ret && !stop) ret = start_audio();
        if (!ret && !stop) return 0;
    }
    if (!playing && !paused && !store.active && !codec_fault) release_workspace();
    publish(ret ? MUSIC_ERROR : (store.active ? MUSIC_IMPORTING : (store.committed ? MUSIC_READY : MUSIC_EMPTY)), ret);
    return ret;
}
static void worker(void *a, void *b, void *c)
{
    ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(c);
    int ret = flash_area_open(PARTITION_ID(music_storage), &area);
    if (!ret && (!device_is_ready(area->fa_dev) || area->fa_size != MUSIC_PLAYER_FLASH_BYTES ||
                 flash_get_write_block_size(area->fa_dev) != 1)) ret = -ENODEV;
    if (!ret) {
        const struct music_player_store_io io = {.read=read_flash,.write=write_flash,.erase=erase_flash,.progress=progress};
        ret = music_player_store_init(&store, &io);
    }
    if (ret) area = NULL;
    if (!ret && store.committed) {
        ret = music_player_store_verify(&store);
        if (!ret) ret = validate_song();
        /* Album/recorder may own the workspace during startup. Validate the
         * actual MP3 on Play rather than permanently hiding a valid song. */
        if (ret == -EBUSY) ret = 0;
        if (ret) store.committed = false;
    }
    publish(ret ? MUSIC_ERROR : (store.committed ? MUSIC_READY : MUSIC_EMPTY), ret);
    LOG_INF("Flash init: error=%d music_owned=%u committed=%u (no automatic format)", ret, store.owned,store.committed);
    for (;;) {
        if (atomic_get(&shutdown_pending) && !store.active) {
            (void)close_audio();
            return;
        }
        struct command cmd;
        if (!k_msgq_get(&commands, &cmd, playing ? K_NO_WAIT : K_MSEC(100))) {
            int result = handle(&cmd);
            if (cmd.request) {
                cmd.request->result = result;
                k_sem_give(&cmd.request->done);
            } else if (result) publish(MUSIC_ERROR, result);
        } else if (playing) play_frame();
        if (store.active && k_uptime_get() - import_activity > 30000) {
            music_player_store_abort(&store);
            release_workspace();
            publish(MUSIC_EMPTY, -ETIMEDOUT);
        }
    }
}
K_THREAD_STACK_DEFINE(worker_stack, 16384);
static struct k_thread worker_thread;
bool music_player_service_shutdown(void)
{
    atomic_set(&shutdown_pending, 1);
    return k_thread_join(&worker_thread, K_NO_WAIT) == 0;
}

void music_player_service_init_with_platform(const struct music_player_platform *hooks)
{
    if (hooks) platform = *hooks;
    k_thread_create(&worker_thread, worker_stack, K_THREAD_STACK_SIZEOF(worker_stack),
                    worker, NULL,NULL,NULL,5,0,K_NO_WAIT);
    music_player_usb_start();
}
void music_player_service_init(void) { music_player_service_init_with_platform(NULL); }
int music_player_service_action(enum music_player_command op)
{
    if (op != MUSIC_TOGGLE && op != MUSIC_RESTART && op != MUSIC_STOP && op != MUSIC_PAUSE && op != MUSIC_LOOP) return -EINVAL;
    struct command cmd = {.op=op};
    return k_msgq_put(&commands, &cmd, K_NO_WAIT);
}
int music_player_service_import(uint8_t op, const uint8_t *data, size_t size, uint32_t *arg, uint32_t *extra)
{
    struct import_request r = {.data=data,.size=size};
    k_sem_init(&r.done, 0, 1);
    struct command cmd = {.op=op,.request=&r};
    int ret = k_msgq_put(&commands, &cmd, K_FOREVER);
    if (!ret) {
        k_sem_take(&r.done, K_FOREVER);
        ret = r.result;
        *arg = r.arg; *extra = r.extra;
    }
    return ret;
}
