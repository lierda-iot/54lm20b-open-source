#ifndef BADGE_BOARD_POWER_H
#define BADGE_BOARD_POWER_H

/* Hold LCD/TP in reset and keep the backlight off without enabling BUCK2. */
int board_lcd_hold_reset(void);

/* Establish the LCD supply before panel reset. */
int board_lcd_power_init(void);

#endif
