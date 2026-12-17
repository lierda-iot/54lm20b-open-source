#ifndef LIOT_PMIC_H
#define LIOT_PMIC_H

#include <stdbool.h>

/** Live inputs and latched events since the last successful acknowledgement. */
struct liot_pmic_inputs
{
    bool key_down;
    bool key_released;
    bool key_wake; /**< Ship was exited by holding the key, even if released since. */
    bool vbus_present;
    bool vbus_detected; /**< VBUS insertion latched since the last Ship request. */
    bool vbus_removed;
};

/**
 * @brief Read the PMIC's first latched reset cause without clearing its logs.
 * @param[out] ship_exit True if the PMIC recorded a Ship exit. This bit can
 *             outlive an MCU reset and cannot identify the key by itself.
 * @return 0 on success or a negative errno. Thread context only.
 */
int liot_pmic_read_ship_exit(bool *ship_exit);

/**
 * @brief Sample the power key and external power.
 * @param[out] inputs Caller-owned snapshot, valid only on success.
 * @return 0 on success or a negative errno on failure.
 * @note One thread-context caller at a time. Consumes key events and clears stale
 *       VBUS removals on reconnection.
 *       Do not share these events with another interrupt or polling client.
 */
int liot_pmic_read_inputs(struct liot_pmic_inputs *inputs);

/**
 * @brief Request battery isolation after the board is ready to power off.
 * @return Normally power is cut. Returns 0 if the write completed, -EBUSY
 *         if VBUS or the key became active, or another negative errno.
 * @note Thread context only. Wait for the removal event after observing VBUS.
 *       Storage and other services that could lose data must be quiescent.
 */
int liot_pmic_enter_ship(void);

#endif
