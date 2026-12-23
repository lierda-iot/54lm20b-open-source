#pragma once
#include "charger.h"
#include <stddef.h>

enum {
    DIAG_PRE = 60, DIAG_POST = 10, DIAG_HEADER = 20, DIAG_ROW = 26,
    DIAG_PER_PAGE = 18, DIAG_PAGES = 4,
    DIAG_PAGE_SIZE = DIAG_HEADER + DIAG_PER_PAGE * DIAG_ROW
};

/* Mode values 0..8 are enum liot_charge_state. Keep the BLE numbering. */
enum { DIAG_UNKNOWN = 9, DIAG_MANUAL, DIAG_DISABLED, DIAG_LOCKED };

/* Single writer. Serialize access with GATT reads in the BLE adapter. */
void diag_update(uint8_t live[DIAG_HEADER], uint32_t ms, const struct liot_battery_sample *s,
                 const struct charge_info *c, const struct charge_policy *p, int sensor_error);
/* Borrowed until the next diag_update. Read only on the sampling thread. */
const uint8_t *diag_capture_row(unsigned int index);
size_t diag_page(unsigned int page, uint8_t *dst);
