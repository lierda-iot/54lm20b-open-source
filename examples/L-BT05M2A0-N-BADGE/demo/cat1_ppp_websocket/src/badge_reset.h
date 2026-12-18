#ifndef BADGE_RESET_H
#define BADGE_RESET_H

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __ZEPHYR__
#include <zephyr/drivers/hwinfo.h>
#endif

/* 只决定是否进入电源自检，绝不解除持久上电锁。 */
static inline int badge_reset_check(const uint32_t cause, const bool debug_enabled,
                                    const int marker_status)
{
    if (marker_status != 0) { return marker_status; }
    uint32_t allowed = RESET_PIN | RESET_POR | RESET_DEBUG;
    if (debug_enabled) { allowed |= RESET_SOFTWARE; }
    return (cause & ~allowed) != 0U ? -ECANCELED : 0;
}

#endif
