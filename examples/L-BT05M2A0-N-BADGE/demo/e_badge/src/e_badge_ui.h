#ifndef E_BADGE_UI_H
#define E_BADGE_UI_H
#include "lvgl.h"
#include "cat1/cat1.h"
void e_badge_ui_signal(enum cat1_signal signal);
#include <stdint.h>
struct e_badge_battery_view;
/* Render the v3 introduction on the initial LVGL screen, before touch registration. */
void e_badge_ui_boot(void);
void e_badge_ui_friend_poll(uint32_t now);
void e_badge_ui_battery(const struct e_badge_battery_view *view);
/**
 * @brief Create the 360x360 menu, theme settings, recorder and placeholder pages.
 * @param[in] input_fault_count Optional monotonic touch fault counter. NULL
 * disables fault checks. The callback must remain valid for the UI lifetime.
 * @return Root screen owned by the LVGL object tree; repeated calls return
 * the same screen. Returns NULL if decoder registration fails.
 * Do not delete it while the UI is in use.
 * @pre LVGL and its display have been initialized.
 * @note Call and process events only on the LVGL thread. A fault observed
 * between press and release cancels that action.
 */
lv_obj_t *e_badge_ui_create(uint32_t (*input_fault_count)(void));
#endif
