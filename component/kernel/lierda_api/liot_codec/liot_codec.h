/* SPDX-License-Identifier: Apache-2.0 */
#ifndef LIOT_CODEC_H
#define LIOT_CODEC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* OpenSDK source API; not ABI-compatible with Cat.1 audio libraries.
 * Implemented by liot_codec.c and the selected platform backend.
 *
 * All int results: 0 on success, negative errno on failure. Expected errors
 * include -EINVAL, -ENODEV, -ENOTSUP, -EBUSY, -EAGAIN, -ETIMEDOUT, -EOVERFLOW and -EIO.
 * Functions are thread-context APIs, not ISR APIs. The implementation must
 * serialize state/register operations. Concurrent TX and RX are permitted;
 * only one caller per direction. Stop/close/reconfigure require outstanding
 * I/O calls to finish first. Configuration is copied during initialization.
 *
 * The playback demo selects ES8311 at 7-bit address 0x18; MCU supplies clocks.
 * Hardware pins, bus instances and MCLK frequency come from devicetree.
 */
typedef struct liot_codec_context *liot_codec_handle_t;

typedef enum {
    LIOT_CODEC_RECORD = 1U << 0,
    LIOT_CODEC_PLAYBACK = 1U << 1,
    LIOT_CODEC_DUPLEX = LIOT_CODEC_RECORD | LIOT_CODEC_PLAYBACK,
} liot_codec_mode_t;

/* Follow the LCD device-selection convention: board code declares a global
 * constant device with LIOT_ADD_CODEC and assigns config.codecDev. Do not
 * select drivers by editing headers or including chip-specific headers.
 * Callbacks run under the service lifecycle lock and return 0 / negative
 * errno. Use liot_hal_codec_* accessors/transport from liot_codecDev.h;
 * never dereference service-private state or recursively call public APIs.
 * PCM transfers use the platform data interface, not this operation table.
 */
typedef struct {
    /* Mandatory. Validate format/MCLK before programming. Supply and required
     * clocks are available; success leaves the chip stopped and muted.
     */
    int (*init)(liot_codec_handle_t handle);
    /* Mandatory. Release chip resources before clocks/power are removed;
     * also handle partial initialization during service error rollback.
     */
    int (*deinit)(liot_codec_handle_t handle);
    /* Mandatory, idempotent. Start leaves output muted for settings restore;
     * stop mutes/suspends the chip before the service stops MCU clocks.
     */
    int (*start)(liot_codec_handle_t handle);
    int (*stop)(liot_codec_handle_t handle);
    /* Required for playback: volume 0..100; mute independent of saved volume.
     * Register conversion and chip-specific sequencing belong to the driver.
     */
    int (*set_volume)(liot_codec_handle_t handle, uint8_t percent);
    int (*set_mute)(liot_codec_handle_t handle, bool mute);
    /* Optional. NULL or unsupported dB settings produce -ENOTSUP. */
    int (*set_mic_gain)(liot_codec_handle_t handle, float gain_db);
} liot_codec_Device_func_t;

typedef struct {
    uint16_t id;        /* Driver model identifier, not the I2C address. */
    const char *name;
    uint32_t mode_mask; /* Supported LIOT_CODEC_RECORD/PLAYBACK flags. */
} liot_codec_Device_info_t;

typedef struct {
    liot_codec_Device_func_t func;
    liot_codec_Device_info_t info;
} liot_codec_Device_t;
typedef liot_codec_Device_t liot_hal_codecDev_t;

#ifdef __cplusplus
#define LIOT_ADD_CODEC(device) extern "C" const liot_hal_codecDev_t device
#else
#define LIOT_ADD_CODEC(device) extern const liot_hal_codecDev_t device
#endif

typedef struct {
    const liot_hal_codecDev_t *codecDev; /* Required; static lifetime. */
    liot_codec_mode_t mode;
    uint32_t sample_rate_hz;
    uint8_t sample_bits;       /* Signed PCM: initially 16 bits. */
    uint8_t slot_bits;         /* Initially 16, equal to sample_bits. */
    uint8_t channels;          /* Initially 2 interleaved I2S slots. */
} liot_codec_config_t;

/* Baseline for the existing 4.096 MHz MCLK overlay, not a runtime setting.
 * Other formats/rates must be validated against both Codec and controller.
 * Two I2S slots do not imply two independent analog microphone inputs.
 */
#define LIOT_CODEC_DEFAULT_SAMPLE_RATE_HZ 16000U
#define LIOT_CODEC_DEFAULT_SAMPLE_BITS    16U
#define LIOT_CODEC_DEFAULT_SLOT_BITS      16U
#define LIOT_CODEC_DEFAULT_CHANNELS       2U

/* Timeout units for read/write: milliseconds; 0 = do not wait,
 * -1 = wait indefinitely; values below -1 are invalid. Timeout is the total
 * API wait budget, not a fresh timeout for each internal DMA block.
 */
#define LIOT_CODEC_NO_WAIT      0
#define LIOT_CODEC_WAIT_FOREVER (-1)

/* Single physical Codec instance. On failure, *handle must be NULL and
 * resources acquired by this call must be released. A second init returns
 * -EBUSY. Success leaves the stream stopped and output muted; start enables
 * the configured direction(s). No user PCM is transferred during init; private zeros prime the clocks.
 */
int liot_codec_init(const liot_codec_config_t *config,
                    liot_codec_handle_t *handle);

/* Release this instance's resources and regulator reference. Invalidate the
 * handle on success; never disable a shared I2C controller used by others.
 */
int liot_codec_close(liot_codec_handle_t handle);

/* Return a copy of the accepted configuration. */
int liot_codec_get_config(liot_codec_handle_t handle,
                          liot_codec_config_t *config);

/* Start all configured directions and apply the saved mute/volume settings.
 * Starting an already running stream succeeds without restarting hardware.
 * Stop mutes output, aborts/discards queued PCM, then stops the audio clocks;
 * it is not a drain operation. Stopping a stopped instance succeeds.
 */
int liot_codec_start(liot_codec_handle_t handle);
int liot_codec_stop(liot_codec_handle_t handle);

/* Synchronous PCM byte interfaces. Buffers remain owned by the caller;
 * backend DMA must not access them after return, including error returns.
 * Data is interleaved signed little-endian PCM in configured slot order.
 * Size must be nonzero and a multiple of channels * sample_bits / 8.
 * Transfer requires a running stream and the corresponding mode flag.
 *
 * bytes_written/bytes_read are mandatory, initialized to 0 by the callee,
 * and report whole PCM frames accepted/copied even on error. Success means
 * the entire requested size was accepted/copied. -EAGAIN means a no-wait
 * request could not complete; -ETIMEDOUT means its finite budget expired.
 * A successful write means the backend owns a copy, not that the speaker
 * has finished playing it. This API does not decode MP3/Opus data.
 */
int liot_codec_write(liot_codec_handle_t handle, const void *pcm, size_t size,
                     size_t *bytes_written, int32_t timeout_ms);
int liot_codec_read(liot_codec_handle_t handle, void *pcm, size_t size,
                    size_t *bytes_read, int32_t timeout_ms);

/* Logical output volume 0..100; the device implementation defines the
 * percent-to-dB curve. These are not raw register values. Init defaults:
 * volume=0, muted=true, microphone gain=0 dB. Settings made while stopped
 * are saved and applied on start. On hardware failure retain prior settings.
 */
int liot_codec_set_volume(liot_codec_handle_t handle, uint8_t percent);
int liot_codec_set_mute(liot_codec_handle_t handle, bool mute);

/* Input gain in dB; unsupported values return -ENOTSUP. The selected driver
 * defines the gain stage: ES8311 microphone gain uses 6 dB steps; ES8375
 * controls ADC OSR digital gain (-31..32 dB, 1 dB steps), not its analog PGA.
 */
int liot_codec_set_mic_gain(liot_codec_handle_t handle, float gain_db);

#ifdef __cplusplus
}
#endif

#endif /* LIOT_CODEC_H */
