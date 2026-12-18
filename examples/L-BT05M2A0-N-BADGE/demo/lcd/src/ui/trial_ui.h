#ifndef TRIAL_UI_H
#define TRIAL_UI_H

#include <stdbool.h>

/* Call once on the LVGL/UI thread, after display and input registration. */
void trial_ui_init(bool touch_available);
/* Call after display registration, before touch initialization. */
void trial_ui_show_boot_image(void);

#endif
