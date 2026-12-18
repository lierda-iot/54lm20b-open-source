#include <stdio.h>

/* Zephyr drivers/hwinfo.h 的复位原因位，主机不依赖板级 SDK。 */
#define RESET_PIN      (1U << 0)
#define RESET_SOFTWARE (1U << 1)
#define RESET_POR      (1U << 3)
#define RESET_DEBUG    (1U << 5)
#include "badge_reset.h"

int main(void)
{
    if (badge_reset_check(0x02U, true, 0) != 0) {
        fputs("FAIL: 调试已开启、上电锁为空时，0x02 应进入电源自检\n", stderr);
        return 1;
    }
    /* 穷举 4 个许可位的组合，检查每个额外故障位和保护区错误。 */
    const uint32_t optional = RESET_PIN | RESET_POR | RESET_DEBUG | RESET_SOFTWARE;
    for (uint32_t cause = 0U; cause <= optional; cause++) {
        if ((cause & ~optional) != 0U) { continue; }
        for (int attached = 0; attached <= 1; attached++) {
            const bool blocked = !attached && ((cause & RESET_SOFTWARE) != 0U);
            if (badge_reset_check(cause, attached, 0) != (blocked ? -ECANCELED : 0) ||
                badge_reset_check(cause, attached, -EACCES) != -EACCES ||
                badge_reset_check(cause, attached, -EIO) != -EIO) {
                fprintf(stderr, "复位或上电锁判定错误 cause=0x%x debug=%d\n", cause, attached);
                return 1;
            }
            for (uint32_t bit = 1U; bit != 0U; bit <<= 1U) {
                if ((bit & optional) != 0U) { continue; }
                if (badge_reset_check(cause | bit, attached, 0) != -ECANCELED ||
                    badge_reset_check(cause | bit, attached, -EACCES) != -EACCES) {
                    fprintf(stderr, "故障位判定错误 cause=0x%x debug=%d\n", cause | bit, attached);
                    return 1;
                }
            }
        }
    }
    puts("PASS: 调试软件复位、复位组合、异常位及上电锁");
    return 0;
}
