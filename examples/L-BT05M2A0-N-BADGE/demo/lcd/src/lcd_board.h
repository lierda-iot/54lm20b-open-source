#ifndef LCD_BOARD_H
#define LCD_BOARD_H
#include "liot_lcd.h"

/* App canvas/buffer geometry for this board, not a public driver API. */
#define DISP_HOR_RES 360
#define DISP_VER_RES 360
#define DISP_BUF_LINES 40
#define DISP_BUF_SIZE (DISP_HOR_RES * DISP_BUF_LINES)
extern liot_lcd_handle_t board_lcd;
/* Start USB logging without waiting for a terminal; LCD may continue on error. */
int lcd_board_log_init(void);
int board_lcd_init(void);
uint32_t board_lcd_requested_frequency(void);
#endif
