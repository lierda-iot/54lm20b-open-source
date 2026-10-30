/* SPDX-License-Identifier: Apache-2.0 */
#ifndef LIOT_CODEC_DEV_H
#define LIOT_CODEC_DEV_H

#include "liot_codec.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Driver-side hardware access, following driver/lcd/inc/liot_lcdDev.h.
 * Device types, .func/.info and LIOT_ADD_CODEC live in liot_codec.h.
 * The future chip .c defines a constant liot_hal_codecDev_t device object;
 * board code selects it through config.codecDev without editing headers.
 * No chip-specific selection header or separate driver factory is needed.
 */
typedef liot_codec_handle_t liot_hal_codec_handle_t;

/* Copy the accepted stream configuration and board MCLK (Hz). Available
 * during device init and later callbacks, before the public instance is
 * ready. Do not invoke device operations or acquire the service lock again.
 * Both outputs are mandatory and remain unchanged on failure. This accessor
 * replaces reading members of the opaque service handle in chip drivers.
 */
int liot_hal_codec_get_config(liot_hal_codec_handle_t handle,
                              liot_codec_config_t *config, uint32_t *mclk_hz);

/* One 8-bit register address and one 8-bit value per operation.
 * Device callbacks run under the outer service lifecycle lock. Validate the
 * instance without recursively acquiring that lock. The platform owns I2C
 * addressing, bus serialization and controller access. Supply must be on;
 * chip callbacks must not manage regulator references or MCU clock state.
 * Return 0 or negative errno; on read failure leave *value unchanged.
 */
int liot_hal_codec_write_reg(liot_hal_codec_handle_t handle,
                             uint8_t reg, uint8_t value);
int liot_hal_codec_read_reg(liot_hal_codec_handle_t handle,
                            uint8_t reg, uint8_t *value);

/* Thread-context delay for chip initialization and settling. */
void liot_hal_codec_delay_ms(uint32_t milliseconds);

#ifdef __cplusplus
}
#endif

#endif /* LIOT_CODEC_DEV_H */
