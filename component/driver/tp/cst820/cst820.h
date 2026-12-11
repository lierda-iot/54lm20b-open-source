/**
 * @file cst820.h
 * @brief CST820 single-touch input for the AM173Q466466FLS module.
 */
#ifndef CST820_H
#define CST820_H
#include <stdbool.h>
#include <stdint.h>
#define CST820_I2C_ADDR 0x15
#define CST820_PANEL_WIDTH 466
#define CST820_PANEL_HEIGHT 466
struct cst820_point
{
    int16_t x, y;
};
struct cst820_sample
{
    struct cst820_point point;
    bool pressed;
    uint32_t timestamp_ms; /**< Acquisition time, independent of display latency. */
};
struct cst820_input_status
{
    struct cst820_point point;
    bool pressed;
    uint32_t presses, releases;
};
/** @brief Reset/probe the controller and start IRQ-assisted periodic sampling. */
int cst820_init(void);
/** @brief Consume queued input on the single UI thread; retain the last state. */
void cst820_read_input(struct cst820_sample *sample);
/** @brief Obtain a synchronized snapshot without consuming input. */
void cst820_get_input_status(struct cst820_input_status *status);
/** @brief Count faults that must cancel a pending nine-point contact. */
uint32_t cst820_get_fault_count(void);
#endif
