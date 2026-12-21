#ifndef BADGE_RESET_H
#define BADGE_RESET_H

#include <errno.h>
#include <stdint.h>

#ifdef __ZEPHYR__
#include <zephyr/drivers/hwinfo.h>
#endif

/* EN 保持低电平时，即便复位原因不允许发起业务，也读取本次供电状态。 */
static inline int badge_start_check(uint32_t cause, int (*preflight)(void))
{
    const uint32_t allowed = RESET_PIN | RESET_POR | RESET_DEBUG |
                             RESET_SOFTWARE | RESET_LOW_POWER_WAKE;
    const int supply = preflight();
    if (supply) { return supply; }
    return (cause & ~allowed) != 0U ? -ECANCELED : 0;
}

#endif
