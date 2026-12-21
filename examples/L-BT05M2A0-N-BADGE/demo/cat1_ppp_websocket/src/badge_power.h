#ifndef BADGE_POWER_H
#define BADGE_POWER_H

#include <stdbool.h>

/* 仅 BADGE 持有蜂窝电源。每次启动只允许一次申请。 */
int badge_power_start(void);
bool badge_power_active(void);
/* 非零为本轮首次运行保护原因，供 AT、PPP 和网络操作中止使用。 */
int badge_power_fault(void);
int badge_power_finish(bool shutdown_confirmed);

#endif
