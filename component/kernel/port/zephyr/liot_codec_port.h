/* SPDX-License-Identifier: Apache-2.0 */
#ifndef LIOT_CODEC_PORT_H
#define LIOT_CODEC_PORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <zephyr/devicetree.h>

#include "liot_codec.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Internal Zephyr transport contract.
 * Board wiring is defined by the codec demo overlay. Keep this header out
 * of application-facing includes. Do not duplicate GPIO pin numbers here.
 *
 * Control: I2C21 (TWIM21), shared with the board's accelerometer.
 * PCM:     DT_ALIAS(i2s_node0), the LM20B I2S-capable TDM peripheral.
 * Power:   codec-power fixed regulator, driven by PM_CODEC_EN.
 *
 * TDM has no numbered instance label in this SDK; do not invent i2s0/tdm0
 * hardware numbering. i2s-node0 is an application alias for this controller.
 */
#define LIOT_CODEC_PORT_I2C_INSTANCE 21U
#define LIOT_CODEC_PORT_I2C_NODE     DT_NODELABEL(i2c21)
#define LIOT_CODEC_PORT_AUDIO_NODE   DT_ALIAS(i2s_node0)
#define LIOT_CODEC_PORT_DEVICE_NODE  DT_ALIAS(audio_codec)
#define LIOT_CODEC_PORT_POWER_NODE   DT_ALIAS(codec_power)

#ifdef CONFIG_OPENSDK_CODEC_EXTERNAL_PCM
struct liot_codec_pcm_storage {
    uint32_t tx[8][257], rx[8][257]; /* Eight 1024-byte blocks + length per direction. */
};
struct liot_codec_pcm_storage *liot_codec_port_pcm_storage(void);
#endif

/* The Codec lacks a YAML binding in the current SDK. Read reg through DT,
 * obtain the I2C controller from I2C_NODE, and do not DEVICE_DT_GET the Codec
 * node until a matching Codec driver is provided. The transport implementation
 * must verify DT_PARENT(DEVICE_NODE) matches I2C_NODE and that all required
 * nodes are enabled. Address is 7-bit; do not shift it before Zephyr I2C APIs.
 */
#define LIOT_CODEC_PORT_ADDRESS_7BIT DT_REG_ADDR(LIOT_CODEC_PORT_DEVICE_NODE)
#define LIOT_CODEC_PORT_MCLK_HZ     DT_PROP(LIOT_CODEC_PORT_AUDIO_NODE, mck_frequency)

/* 0 on success, negative errno on failure. Thread context only.
 * Single transport instance. Lock/unlock serialize compound Codec register
 * sequences and lifecycle operations; caller acquires the lock before such
 * operations. Other port calls do not acquire this Codec lock recursively.
 * The I2C driver's own bus lock still protects sharing with other devices.
 * All init/error paths must unwind resources acquired by that call.
 */
int liot_codec_port_init(void);
int liot_codec_port_deinit(void);
int liot_codec_port_lock(int32_t timeout_ms);
void liot_codec_port_unlock(void);

/* Enable/disable by acquiring/releasing this transport's regulator reference.
 * Repeated requests for the current state are idempotent, not additional
 * reference acquisitions. Respect regulator startup/off-on delays from DT.
 * Disabling requires the audio stream to be stopped. No separate PA GPIO
 * exists in the documented wiring. Do not toggle the regulator's GPIO via
 * a second GPIO owner, and do not force a shared supply off.
 */
int liot_codec_port_set_power(bool enable);

/* I2C21: one 8-bit register address and one 8-bit value, Codec address from
 * DT. Power must be enabled. On read failure *value remains unchanged.
 * Return errors from the bus; do not mask a failed write with a later read.
 */
int liot_codec_port_write_reg(uint8_t reg, uint8_t value);
int liot_codec_port_read_reg(uint8_t reg, uint8_t *value);

/* TDM used in standard I2S format, MCU supplies BCLK/LRCK/MCLK, Codec is
 * clock target. Reject configs incompatible with DT MCLK or hardware.
 * Configure only while stopped; leave stream stopped on success.
 * Data directions follow config->mode. Do not change MCLK silently.
 */
int liot_codec_port_audio_configure(const liot_codec_config_t *config);

/* Start clocks and the configured directions without transferring user PCM.
 * The transport primes TDM with private silent blocks and pumps
 * them continuously so chip register sequences run with valid clocks. Stop aborts/discards pending PCM and ends DMA access.
 * Codec layer handles chip mute/start/suspend before stopping these clocks.
 */
int liot_codec_port_audio_start(void);
int liot_codec_port_audio_stop(void);

/* Copy-based synchronous boundary; RX overflow returns -EOVERFLOW.
 * Stream errors remain latched until stop/start; DMA must not retain caller buffers.
 * Timeout, frame alignment and partial-count contracts match liot_codec.h.
 * TX/RX may run concurrently; each direction has at most one caller.
 * Do not hold the Codec register/lifecycle lock across blocking PCM I/O.
 */
int liot_codec_port_audio_write(const void *pcm, size_t size,
                               size_t *bytes_written, int32_t timeout_ms);
int liot_codec_port_audio_read(void *pcm, size_t size,
                              size_t *bytes_read, int32_t timeout_ms);

/* Diagnostic counts of payload accepted by i2s_write, not a measurement of
 * voltage/waveforms at the pins or analog speaker output. */
struct liot_codec_port_audio_stats
{
    uint32_t tx_bytes;
    uint32_t tx_blocks;
    uint32_t rx_bytes;
    uint32_t rx_blocks;
    int stream_error;
};
int liot_codec_port_audio_get_stats(struct liot_codec_port_audio_stats *stats);

/* Milliseconds, thread context; for chip-specific startup/settling timing. */
void liot_codec_port_delay_ms(uint32_t delay_ms);
/* Monotonic milliseconds for a single end-to-end I/O timeout budget. */
int64_t liot_codec_port_uptime_ms(void);

#ifdef __cplusplus
}
#endif

#endif /* LIOT_CODEC_PORT_H */
