#include "e_badge_music.h"
#include "e_badge_audio.h"
#include "music_player_service.h"
#include "music_player_store.h"
#include "audio_recorder_store.h"
#include <errno.h>
#include <zephyr/devicetree.h>
#include <zephyr/sys/util.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(e_badge_music_backend, LOG_LEVEL_INF);
BUILD_ASSERT(DT_REG_SIZE(DT_NODELABEL(recorder_storage)) == AUDIO_RECORDER_STORE_BYTES,
             "Recording capacity must match its partition");
BUILD_ASSERT(DT_REG_SIZE(DT_NODELABEL(music_storage)) == MUSIC_PLAYER_FLASH_BYTES,
             "Music capacity must match its partition");
BUILD_ASSERT(DT_REG_ADDR(DT_NODELABEL(recorder_storage)) == 0 &&
                 AUDIO_RECORDER_STORE_BYTES <= DT_REG_ADDR(DT_NODELABEL(music_storage)) &&
                 DT_REG_ADDR(DT_NODELABEL(music_storage)) == 0x100000U &&
                 DT_REG_ADDR(DT_NODELABEL(music_storage)) + MUSIC_PLAYER_FLASH_BYTES <=
                     DT_REG_ADDR(DT_NODELABEL(album_storage)) &&
                 DT_REG_ADDR(DT_NODELABEL(album_storage)) == 0x200000U &&
                 DT_REG_SIZE(DT_NODELABEL(album_storage)) == 0x200000U &&
                 DT_REG_ADDR(DT_NODELABEL(album_storage)) + DT_REG_SIZE(DT_NODELABEL(album_storage)) <= 0x400000U,
             "Recorder, music and album must be non-overlapping within the 4 MiB Flash");

/* Old recorder firmware used all sixteen slots. Normal music-area consent
 * keeps legacy clips protected; only a separate explicit flag permits erasure. */
static int e_badge_music_can_import(void *unused, uint32_t flags)
{
    (void)unused;
    const struct flash_area *area;
    int ret = flash_area_open(PARTITION_ID(music_storage), &area);
    if (ret)
        return ret;
    for (uint32_t offset = 0; offset < area->fa_size; offset += AUDIO_RECORDER_BLOCK_BYTES)
    {
        uint8_t h[32];
        ret = flash_area_read(area, offset, h, sizeof(h));
        if (ret)
            return ret;
        if (audio_recorder_store_is_recording_header(h, sizeof(h)))
        {
            if (!(flags & MUSIC_IMPORT_ERASE_LEGACY_RECORDINGS))
            {
                LOG_ERR("Music region contains legacy recording at offset=0x%x; separate legacy-erasure consent required",
                        offset);
                return -EEXIST;
            }
            LOG_WRN("Confirmed removal of legacy recording at offset=0x%x inside music partition only", offset);
        }
    }
    return 0;
}
void e_badge_music_init(void)
{
    static const struct music_player_platform hooks = {
        .acquire = e_badge_audio_music_acquire,
        .release = e_badge_audio_music_release,
        .can_import = e_badge_music_can_import,
    };
    music_player_service_init_with_platform(&hooks);
}
