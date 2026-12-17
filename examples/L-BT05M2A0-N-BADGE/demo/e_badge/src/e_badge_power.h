#ifndef E_BADGE_POWER_H
#define E_BADGE_POWER_H
#include <stdbool.h>

/* Called once from user_main, before USB, LVGL or storage workers start. */
int e_badge_power_wait(void);

/* Check between UI iterations, with no canvas lock held. */
bool e_badge_power_shutdown_requested(void);
void e_badge_power_shutdown(void);

#endif
