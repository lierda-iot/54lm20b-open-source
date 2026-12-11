#include "user_main.h"
#include "audio_recorder_ui.h"
#include "audio_recorder_service.h"
#include "bl6178.h"
#include "lcd_board.h"
#include "sdk_lvgl.h"
#include "liot_log.h"

#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>

BUILD_ASSERT(DISP_HOR_RES == 360 && DISP_VER_RES == 360, "Recorder layout requires a 360x360 panel");

static void audio_recorder_touch_read(lv_indev_drv_t *driver, lv_indev_data_t *data)
{
    struct bl6178_sample sample;

    ARG_UNUSED(driver);
    bl6178_read_input(&sample);
    data->point.x = sample.point.x;
    data->point.y = sample.point.y;
    data->state = sample.pressed ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
}

int user_main(void)
{
    static lv_indev_drv_t input_driver;

    (void)lcd_board_log_init();
    LIOT_LOG_INF("audio_recorder", "15-second RAM recording, 8kHz LE16 mono, save to Flash after stop");
    lv_init();
    int ret = board_lcd_init();

    if (ret != 0)
    {
        LIOT_LOG_ERR("audio_recorder", "LCD init failed: %d", ret);
        return ret;
    }
    sdk_lvgl_display_register();
    if (lv_disp_get_default() == NULL)
    {
        return -ENODEV;
    }
    lv_scr_load(audio_recorder_ui_create(audio_recorder_service_actions()));
    lv_refr_now(NULL);
    ret = bl6178_init();
    if (ret == 0)
    {
        lv_indev_drv_init(&input_driver);
        input_driver.type = LV_INDEV_TYPE_POINTER;
        input_driver.read_cb = audio_recorder_touch_read;
        if (lv_indev_drv_register(&input_driver) == NULL)
        {
            ret = -ENOMEM;
        }
    }
    if (ret != 0)
    {
        LIOT_LOG_ERR("audio_recorder", "Touch init failed: %d", ret);
        audio_recorder_ui_set_input_available(false);
    }
    audio_recorder_service_init();
    struct audio_recorder_state previous = {0};
    bool have_state = false;
    bool log_connected = false;
    uint32_t log_check_time = 0;

    for (;;)
    {
        struct audio_recorder_state current;

        audio_recorder_service_snapshot(&current);
        uint32_t now = k_uptime_get_32();

        /* Boot errors may precede opening the USB terminal. Report the current
         * state once on each connection, without delaying UI or startup. */
        if ((uint32_t)(now - log_check_time) >= 1000U)
        {
            liot_log_stats_t stats;

            log_check_time = now;
            if (liot_log_get_stats(&stats) == 0)
            {
                if (stats.connected && !log_connected)
                {
                    LIOT_LOG_INF("audio_recorder", "USB connected: phase=%u ready=%u Flash stage=%u error=%d",
                        (unsigned int)current.phase, current.ready,
                        (unsigned int)current.storage_error_stage, current.error);
                    if (current.audio.valid)
                    {
                        LIOT_LOG_INF("audio_recorder", "Audio source=%u id=%u P=%u AC_RMS=%u TX accepted=%u submitted=%u codec=%d",
                            (unsigned int)current.audio.source, current.audio.clip_id, current.audio.pcm.peak,
                            current.audio.pcm.ac_rms, current.audio.tx_bytes, current.audio.dma_bytes,
                            current.audio.codec_result);
                    }
                    if (current.storage_error_stage != AUDIO_RECORDER_STORAGE_NONE)
                    {
                        const struct audio_recorder_flash_probe *probe = &current.flash_probe;

                        LIOT_LOG_ERR("audio_recorder", "Flash probe=%u RDID ret=%d ID=%02x %02x %02x; SFDP ret=%d magic=%02x %02x %02x %02x",
                            probe->attempted, probe->id_error, probe->id[0], probe->id[1], probe->id[2],
                            probe->sfdp_error, probe->sfdp_magic[0], probe->sfdp_magic[1],
                            probe->sfdp_magic[2], probe->sfdp_magic[3]);
                    }
                }
                log_connected = stats.connected;
            }
        }
        if (!have_state || memcmp(&previous, &current, sizeof(current)) != 0)
        {
            audio_recorder_ui_update(&current);
            previous = current;
            have_state = true;
        }
        audio_recorder_ui_tick(k_uptime_get_32());
        lv_task_handler();
        k_msleep(5);
    }
}
