#ifndef LIOT_LCD_H
#define LIOT_LCD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* OpenSDK source API inspired by Cat.1; not binary-compatible with its .a. */
typedef struct liot_lcd_context *liot_lcd_handle_t;
typedef int liot_lcd_errcode_e; /* 0 on success, negative errno on failure. */
enum { LIOT_LCD_OK = 0 };
typedef enum { LIOT_LCD_INTERFACE_QSPI = 0x20 } liot_lcd_interface_type_e;
typedef enum { LIOT_LCD_COLOR_RGB565 = 0 } liot_lcd_color_depth_e;
typedef enum { LIOT_LCD_DIR_0_ANGLE = 0 } liot_lcd_direction_e;
typedef enum { LIOT_LCD_NO_BACKLIGHT, LIOT_LCD_BACKLIGHT_PWM } liot_lcd_blk_type_e;
typedef struct { int16_t x1, y1, x2, y2; } liot_lcd_area_t;

typedef struct {
    int (*init)(liot_lcd_handle_t handle);
    int (*addrSet)(liot_lcd_handle_t handle, uint16_t sx, uint16_t sy,
                   uint16_t ex, uint16_t ey);
    int (*fill)(liot_lcd_handle_t handle, uint16_t sx, uint16_t sy,
                uint16_t ex, uint16_t ey, const void *pixels);
    int (*full)(liot_lcd_handle_t handle, uint16_t sx, uint16_t sy,
                uint16_t ex, uint16_t ey, uint16_t color);
    int (*display_on)(liot_lcd_handle_t handle, bool on);
    int (*sleep_in)(liot_lcd_handle_t handle, bool in);
    int (*refresh)(liot_lcd_handle_t handle);
    /* Extension for LVGL byte order and dirty rectangles in a larger canvas. */
    int (*write_strided)(liot_lcd_handle_t handle, const liot_lcd_area_t *area,
                         const uint16_t *pixels, uint16_t stride_pixels, bool swap_bytes);
    /** @brief Optional panel-command brightness, 0..100 percent; replaces PWM. */
    int (*set_brightness)(liot_lcd_handle_t handle, uint8_t percent);
} liot_lcd_Device_func_t;

typedef struct {
    uint16_t id;
    uint32_t interface;
    uint16_t width, height;
    liot_lcd_direction_e direction;
    liot_lcd_color_depth_e color_depth;
} liot_lcd_Device_info_t;
typedef struct {
    liot_lcd_Device_func_t func;
    liot_lcd_Device_info_t info;
} liot_lcd_Device_t;
typedef liot_lcd_Device_t liot_hal_lcdDev_t;
#ifdef __cplusplus
#define LIOT_ADD_DISPLAY(device) extern "C" const liot_hal_lcdDev_t device
#else
#define LIOT_ADD_DISPLAY(device) extern const liot_hal_lcdDev_t device
#endif

typedef struct {
    liot_lcd_interface_type_e type;
    struct {
        uint32_t speed;         /* Hz; current port supports 8/16/32/64 MHz. */
        uint32_t command_speed; /* 0 selects speed, or 8 MHz when speed=64 MHz. */
        bool sync;             /* Current backend requires true. */
    } qspi;
    struct { liot_lcd_blk_type_e type; uint8_t initial_level; } blk;
    struct { uint16_t assert_ms, release_ms; } rst;
} liot_lcd_interface_t;
typedef struct {
    liot_lcd_interface_t interface;
    const liot_hal_lcdDev_t *lcdDev;
} liot_lcd_config_t;

/* Single hardware display instance. Configuration is copied; device must have
 * static lifetime. Calls are serialized; do not invoke these APIs from ISR or
 * recursively from a driver callback. Hardware pins come from device tree. */
liot_lcd_handle_t liot_lcd_init(const liot_lcd_config_t *config);
int liot_lcd_init_ex(const liot_lcd_config_t *config, liot_lcd_handle_t *handle);
int liot_lcd_close(liot_lcd_handle_t handle);
const liot_lcd_Device_info_t *liot_lcd_get_info(liot_lcd_handle_t handle);
uint32_t liot_lcd_get_frequency(liot_lcd_handle_t handle);
int liot_lcd_write(liot_lcd_handle_t handle, uint16_t sx, uint16_t sy,
                    uint16_t ex, uint16_t ey, const void *pixels);
int liot_lcd_clear_screen(liot_lcd_handle_t handle, uint16_t color);
/* Inclusive coordinates. NULL pixels selects a solid fill. RGB565 input is
 * numeric unless swap_bytes=true. Caller owns the buffer until return. */
int liot_lcd_write_area(liot_lcd_handle_t handle, const liot_lcd_area_t *area,
                         const uint16_t *pixels, uint16_t solid, bool swap_bytes);
int liot_lcd_write_area_strided(liot_lcd_handle_t handle, const liot_lcd_area_t *area,
                                 const uint16_t *pixels, uint16_t stride_pixels,
                                 uint16_t solid, bool swap_bytes);
int liot_lcd_set_brightness(liot_lcd_handle_t handle, uint8_t percent);
uint8_t liot_lcd_get_brightness(liot_lcd_handle_t handle);
int liot_lcd_display_on(liot_lcd_handle_t handle);
int liot_lcd_display_off(liot_lcd_handle_t handle);
int liot_lcd_sleep_in(liot_lcd_handle_t handle);
int liot_lcd_sleep_out(liot_lcd_handle_t handle);
int liot_lcd_refresh(liot_lcd_handle_t handle);

#ifdef __cplusplus
}
#endif
#endif
