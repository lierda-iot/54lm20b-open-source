#ifndef LIOT_LCD_PORT_H
#define LIOT_LCD_PORT_H
/* Private contract shared by the LCD API implementation and Zephyr backend. */
#include "liot_lcd.h"

struct liot_lcd_context {
    liot_lcd_config_t config;
    bool active, ready;
    uint8_t brightness;
};
bool liot_lcd_internal_active(liot_lcd_handle_t handle);
void liot_lcd_port_lock(void);
void liot_lcd_port_unlock(void);
int liot_lcd_port_open(liot_lcd_handle_t handle);
void liot_lcd_port_close(liot_lcd_handle_t handle);
int liot_lcd_port_begin(liot_lcd_handle_t handle);
int liot_lcd_port_end(liot_lcd_handle_t handle);
int liot_lcd_port_brightness(liot_lcd_handle_t handle, uint8_t percent);
#endif
