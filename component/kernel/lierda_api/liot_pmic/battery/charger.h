#pragma once
#include "liot_pmic.h"

enum charge_reason {
    READY, NO_USB, NO_SAMPLE,
    /* BLE reason 3 is reserved for the legacy voltage guard. */
    BAD_NTC = 4, TEMPERATURE,
    PROTECTION, IO_ERROR, REQUIRE_BUTTON, PROFILE_CHANGED
};

struct charge_info {
    uint16_t ma, mv, warm_mv;
    uint8_t iterm_pct, ilim_code;
    uint8_t bus, reason;
    bool enabled, valid, ntc, recharge;
};

/* Register readback only. No acknowledgement, disable or recovery on errors. */
struct charge_info charge_observe(void);
bool charge_allowed_ma(uint16_t ma);
int charge_prepare(uint16_t ma);
int charge_stop(void);
struct charge_info charge_update(const struct liot_battery_sample *s, bool start,
                                 uint16_t ma);


struct charge_policy {
    uint16_t target;
    bool pending, manual_stop;
    uint8_t fault; /* Remains latched across VBUS changes until authorized recovery. */
};

int charge_init(struct charge_policy *policy);
/* request = -1 for telemetry only, 0 to stop, otherwise the target in mA. */
struct charge_info charge_step(struct charge_policy *policy,
                               const struct liot_battery_sample *s,
                               int request, bool authorized);
