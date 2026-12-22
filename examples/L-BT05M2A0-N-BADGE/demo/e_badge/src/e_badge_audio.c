#include "e_badge_audio.h"
#include "e_badge_display.h"
#include "music_player_mp3.h"
#include "audio_recorder_state.h"
#include "audio_recorder_service.h"
#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

/* UI writes the setting; each playback worker snapshots it before codec start. */
static atomic_t playback_volume = ATOMIC_INIT(CONFIG_E_BADGE_PLAYBACK_VOLUME);

uint8_t e_badge_audio_volume(void)
{
    return (uint8_t)atomic_get(&playback_volume);
}

void e_badge_audio_set_volume(uint8_t percent)
{
    atomic_set(&playback_volume, percent > 100U ? 100U : percent);
}

enum e_badge_audio_owner
{
    AUDIO_FREE,
    AUDIO_RECORDER,
    AUDIO_MUSIC,
    AUDIO_ALBUM
};
static enum e_badge_audio_owner owner;
static bool music_pending, music_released, album_pending, album_released;
K_SEM_DEFINE(e_badge_album_grant, 0, 1);
static int album_result;
K_MUTEX_DEFINE(e_badge_audio_lock);
K_SEM_DEFINE(e_badge_music_grant, 0, 1);
static int music_result;
static bool ui_priority_saved;
static int ui_original_priority;

/* UI thread only. During audio the hardware pump (3), capture (4) and codec/
 * writer (5) run before rendering (9). Restore the caller's priority on release. */
static void e_badge_audio_ui_priority(bool active)
{
    if (active && !ui_priority_saved) {
        ui_original_priority = k_thread_priority_get(k_current_get());
        ui_priority_saved = true;
        if (ui_original_priority < 9) k_thread_priority_set(k_current_get(), 9);
    } else if (!active && ui_priority_saved) {
        ui_priority_saved = false;
        k_thread_priority_set(k_current_get(), ui_original_priority);
    }
}

bool e_badge_audio_recorder_available(void)
{
    k_mutex_lock(&e_badge_audio_lock, K_FOREVER);
    bool available = (owner == AUDIO_FREE || owner == AUDIO_RECORDER) && !music_pending && !album_pending;
    k_mutex_unlock(&e_badge_audio_lock);
    return available;
}
int e_badge_audio_recorder_begin(void)
{
    k_mutex_lock(&e_badge_audio_lock, K_FOREVER);
    int ret = (owner != AUDIO_FREE && owner != AUDIO_RECORDER) || music_pending || album_pending ? -EBUSY : 0;
    if (!ret)
    {
        owner = AUDIO_RECORDER;
        e_badge_display_set_audio_active(true);
    }
    k_mutex_unlock(&e_badge_audio_lock);
    if (!ret) e_badge_audio_ui_priority(true);
    return ret;
}
void e_badge_audio_recorder_poll(bool retained)
{
    k_mutex_lock(&e_badge_audio_lock, K_FOREVER);
    if (!retained && owner == AUDIO_RECORDER)
        owner = AUDIO_FREE;
    k_mutex_unlock(&e_badge_audio_lock);
}
int e_badge_audio_music_acquire(void *context)
{
    (void)context;
    k_mutex_lock(&e_badge_audio_lock, K_FOREVER);
    if (owner == AUDIO_RECORDER || owner == AUDIO_ALBUM || album_pending)
    {
        k_mutex_unlock(&e_badge_audio_lock);
        return -EBUSY;
    }
    music_pending = true;
    k_mutex_unlock(&e_badge_audio_lock);
    k_sem_take(&e_badge_music_grant, K_FOREVER);
    return music_result;
}
void e_badge_audio_music_release(void *context)
{
    (void)context;
    k_mutex_lock(&e_badge_audio_lock, K_FOREVER);
    music_released = true;
    k_mutex_unlock(&e_badge_audio_lock);
}
int e_badge_audio_album_begin(void)
{
    k_mutex_lock(&e_badge_audio_lock, K_FOREVER);
    int ret = owner != AUDIO_FREE || music_pending || album_pending ? -EBUSY : 0;
    if (!ret)
    {
        owner = AUDIO_ALBUM;
        e_badge_display_set_audio_active(true);
    }
    k_mutex_unlock(&e_badge_audio_lock);
    return ret;
}
int e_badge_audio_album_acquire(void)
{
    k_mutex_lock(&e_badge_audio_lock, K_FOREVER);
    if (owner != AUDIO_FREE || music_pending || album_pending)
    {
        k_mutex_unlock(&e_badge_audio_lock);
        return -EBUSY;
    }
    album_pending = true;
    k_mutex_unlock(&e_badge_audio_lock);
    k_sem_take(&e_badge_album_grant, K_FOREVER);
    return album_result;
}
void e_badge_audio_album_release(void)
{
    k_mutex_lock(&e_badge_audio_lock, K_FOREVER);
    album_released = true;
    k_mutex_unlock(&e_badge_audio_lock);
}
void e_badge_audio_poll(void)
{
    /* LVGL thread only. No framebuffer switch is performed by an audio worker. */
    k_mutex_lock(&e_badge_audio_lock, K_FOREVER);
    if (album_released)
    {
        album_released = false;
        if (owner == AUDIO_ALBUM) { owner = AUDIO_FREE; }
    }
    if (album_pending)
    {
        album_result = owner == AUDIO_FREE ? 0 : -EBUSY;
        if (!album_result)
        {
            owner = AUDIO_ALBUM;
            e_badge_display_set_audio_active(true);
        }
        album_pending = false;
        k_sem_give(&e_badge_album_grant);
    }
    if (music_released)
    {
        music_released = false;
        if (owner == AUDIO_MUSIC)
            owner = AUDIO_FREE;
    }
    if (music_pending)
    {
        music_result = owner == AUDIO_FREE ? 0 : -EBUSY;
        if (!music_result)
        {
            e_badge_display_set_audio_active(true);
            music_result =
                mp3_decoder_bind_workspace(e_badge_display_audio_buffer(), e_badge_display_audio_buffer_size());
            if (!music_result)
                owner = AUDIO_MUSIC;
        }
        music_pending = false;
        k_sem_give(&e_badge_music_grant);
    }
    audio_recorder_service_idle_prepare(owner == AUDIO_FREE || owner == AUDIO_RECORDER);
    e_badge_display_set_audio_active(owner != AUDIO_FREE);
    bool active = owner != AUDIO_FREE;
    k_mutex_unlock(&e_badge_audio_lock);
    e_badge_audio_ui_priority(active);
}
