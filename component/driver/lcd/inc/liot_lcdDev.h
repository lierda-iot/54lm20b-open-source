#ifndef LIOT_LCD_DEV_H
#define LIOT_LCD_DEV_H
#include "liot_lcd.h"

typedef liot_lcd_handle_t liot_hal_lcd_handle_t;
typedef struct {
    uint8_t instruction;
    uint32_t address;
    uint8_t command_length, address_length;
    bool quad;
    const void *data;
    size_t length;
} liot_lcd_packet_t;

/* Driver-side transport. Driver callbacks execute with the public API lock and
 * one outer runtime-PM reference held. Send a complete header+payload under one
 * CS assertion; lane selection and clocks are handled by the platform port. */
int liot_hal_lcd_transmit(liot_hal_lcd_handle_t handle, const liot_lcd_packet_t *packet);
void liot_hal_lcd_delay_ms(uint32_t milliseconds);
#endif
