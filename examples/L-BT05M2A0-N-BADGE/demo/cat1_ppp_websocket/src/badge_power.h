#ifndef BADGE_POWER_H
#define BADGE_POWER_H

#include <stdbool.h>
#include <stdint.h>
#include <errno.h>

/* 只有已完成串口交接的驻网监测可越过时限，不豁免任何供电故障。 */
static inline int badge_power_guard(int fault, int64_t elapsed, int64_t limit, bool monitoring)
{
    if (fault) { return fault; }
    return !monitoring && elapsed >= limit ? -ETIME : 0;
}

/* 仅 BADGE 持有蜂窝电源。每次启动只允许一次申请。 */
int badge_power_start(void);
int badge_power_enter_monitor(void);
bool badge_power_active(void);
/* 非零为本轮首次运行保护原因，供 AT、PPP 和网络操作中止使用。 */
int badge_power_fault(void);
int badge_power_finish(bool shutdown_confirmed);

#endif
