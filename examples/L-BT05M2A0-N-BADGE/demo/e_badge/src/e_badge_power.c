#include "e_badge_power.h"
#include "cat1/cat1.h"
#include "e_badge_gsensor.h"
#include "e_badge_gnss.h"
#include "friend/connection.h"
#include "battery/e_badge_battery.h"
#include "e_badge_power_key.h"
#include "e_badge_audio.h"
#include "e_badge_album_service.h"
#include "audio_recorder_service.h"
#include "music_player_service.h"
#include "board_power.h"
#include "lcd_board.h"
#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/drivers/hwinfo.h>
#include <zephyr/drivers/regulator.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/reboot.h>

LOG_MODULE_REGISTER(e_badge_power, LOG_LEVEL_INF);
BUILD_ASSERT(DT_PROP(DT_ALIAS(liot_pmic), ship_to_active_time_ms) == 32,
             "Use short PMIC debounce; the MCU times K1");

static struct e_badge_power_key running_key;
static atomic_t shutdown_requested;
static void sample_key(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(key_work, sample_key);

/* Keep sampling independent of LVGL, including long GIF decodes. Only
 * the UI thread can begin shutdown, after it releases the canvas lock. */
static void sample_key(struct k_work *work)
{
    ARG_UNUSED(work);
    struct liot_pmic_inputs inputs;
    int ret = liot_pmic_read_inputs(&inputs);
    if (ret)
    {
        LOG_ERR_RATELIMIT("K1 read failed: %d", ret);
    }
    else
    {
        e_badge_power_track_vbus(&running_key, &inputs);
    }
    if (e_badge_key_held(&running_key, ret ? NULL : &inputs, k_uptime_get()))
    {
        atomic_set(&shutdown_requested, 1);
        return;
    }
    k_work_schedule(&key_work, K_MSEC(ret ? 250 : 20));
}

bool e_badge_power_shutdown_requested(void)
{
    return atomic_get(&shutdown_requested) != 0;
}

int e_badge_power_wait(void)
{
    struct e_badge_power_key state = {0};
    const struct device *mic = DEVICE_DT_GET(DT_ALIAS(mic_power));
    int ret = board_lcd_hold_reset();
    if (ret)
    {
        return ret;
    }

    uint32_t reset = 0;
    bool ship_exit = false, first = true;
    (void)hwinfo_get_reset_cause(&reset);
    ret = liot_pmic_read_ship_exit(&ship_exit);
    if (ret)
    {
        LOG_WRN("nPM1300 reset cause unavailable: %d", ret);
    }
    for (;;)
    {
        struct liot_pmic_inputs inputs;
        ret = liot_pmic_read_inputs(&inputs);
        if (!ret && first)
        {
            first = false;
            LOG_INF("Boot reset=0x%x ship_exit=%d key_exit=%d down=%d vbus=%d detected=%d",
                    reset, ship_exit, inputs.key_wake, inputs.key_down,
                    inputs.vbus_present, inputs.vbus_detected);
        }
        enum e_badge_power_action action =
            e_badge_power_update(&state, ret ? NULL : &inputs, k_uptime_get());
        if (ret)
        {
            LOG_ERR_RATELIMIT("nPM1300 inputs failed: %d", ret);
            k_msleep(250);
            continue;
        }
        /* Collect real VBAT samples during the hold, before lighting the LCD. */
        if (inputs.vbus_present || inputs.key_down)
        {
            e_badge_battery_start();
        }
        if (action == E_BADGE_START)
        {
            LOG_INF("K1 accepted, vbus=%d uptime=%u ms", inputs.vbus_present, k_uptime_get_32());
            running_key.wait_release = inputs.key_down;
            running_key.wait_removal = state.wait_removal;
            break;
        }
        if (action == E_BADGE_SHIP)
        {
            e_badge_battery_stop();
            ret = liot_pmic_enter_ship();
            /* A successful command normally removes MCU power. If USB or
             * a key raced the command, sample again instead of starting. */
            if (ret && ret != -EBUSY)
            {
                LOG_ERR_RATELIMIT("nPM1300 Ship request failed: %d", ret);
            }
            k_msleep(ret == -EBUSY ? 20 : 250);
            continue;
        }
        k_msleep(20);
    }

    /* Restore the recorder's original 1.8 V LDO2 supply only after startup. */
    ret = device_is_ready(mic) ? regulator_enable(mic) : -ENODEV;
    if (ret)
    {
        LOG_ERR("Microphone supply unavailable: %d", ret);
    }
    k_work_schedule(&key_work, K_MSEC(20));
    return 0;
}

void e_badge_power_shutdown(void)
{
    uint8_t brightness = liot_lcd_get_brightness(board_lcd);
    (void)liot_lcd_set_brightness(board_lcd, 0);
    LOG_INF("K1 shutdown: finishing storage operations");
    int ret = audio_recorder_service_shutdown();
    if (ret)
    {
        /* Keep the RAM tail and the Retry button available. */
        LOG_ERR("Shutdown cancelled: unsaved recording (%d)", ret);
        (void)liot_lcd_set_brightness(board_lcd, brightness);
        atomic_clear(&shutdown_requested);
        k_work_reschedule(&key_work, K_MSEC(20));
        return;
    }

    friend_close();
    bool album_done = false, music_done = false;
    while (!album_done || !music_done)
    {
        /* Workers may be blocked waiting for a UI workspace grant. */
        e_badge_audio_poll();
        album_done = album_done || e_badge_album_service_shutdown();
        music_done = music_done || music_player_service_shutdown();
        k_msleep(5);
    }

    e_badge_gsensor_close();
    cat1_shutdown();
    e_badge_gnss_close();
    music_player_usb_shutdown();
    e_badge_battery_stop();
    for (;;)
    {
        struct liot_pmic_inputs inputs;
        ret = liot_pmic_read_inputs(&inputs);
        enum e_badge_power_action target =
            e_badge_shutdown_target(&running_key, ret ? NULL : &inputs);
        if (target == E_BADGE_USB_STANDBY)
        {
            /* Reset into the dark startup gate, dropping CDC and resetting
             * the single-use workers without displaying the menu. */
            sys_reboot(SYS_REBOOT_COLD);
        }
        if (target == E_BADGE_SHIP)
        {
            ret = liot_pmic_enter_ship();
            k_msleep(250);
        }
        if (ret && ret != -EBUSY)
        {
            LOG_ERR_RATELIMIT("Shutdown PMIC error: %d", ret);
        }
        k_msleep(20);
    }
}
