#ifndef LIOT_PMIC_H
#define LIOT_PMIC_H

#include <stdbool.h>
#include <stdint.h>

enum liot_charge_state
{
    LIOT_CHARGE_BATTERY,
    LIOT_CHARGE_USB_IDLE,
    LIOT_CHARGE_TRICKLE,
    LIOT_CHARGE_CC,
    LIOT_CHARGE_CV,
    LIOT_CHARGE_COMPLETE,
    LIOT_CHARGE_PAUSED,
    LIOT_CHARGE_SUPPLEMENT,
    LIOT_CHARGE_FAULT,
};

struct liot_battery_sample
{
    uint16_t voltage_mv;
    uint16_t ntc_adc; /* Raw 10-bit ratio when current and NTC were requested. */
    uint32_t ntc_reference_ohms; /* Zero if unavailable or disabled. */
    int32_t current_ua; /* Positive on discharge, negative on charge. */
    bool current_valid;
    bool vbus_present;
    enum liot_charge_state state;
    uint8_t charger_status;
    uint8_t charger_error; /* Latched hardware reason, never cleared here. */
    uint16_t voltage_adc;
    uint16_t current_adc; /* Check current_valid before interpreting this code. */
    uint8_t current_status;
    uint8_t vbus_status;
};

/** Trigger a one-shot ADC measurement. One caller owns the ADC until read.
 * The optional current and NTC channels use existing limits and bias, read-only.
 */
int liot_pmic_battery_start(bool with_current);

/** Read the pending measurement. Returns -EAGAIN until the ADC is ready. */
int liot_pmic_battery_read(struct liot_battery_sample *sample);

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
