#include <stdio.h>

/* Zephyr drivers/hwinfo.h 的复位原因位，主机不依赖板级 SDK。 */
#define RESET_PIN      (1U << 0)
#define RESET_SOFTWARE (1U << 1)
#define RESET_POR      (1U << 3)
#define RESET_DEBUG    (1U << 5)
#define RESET_LOW_POWER_WAKE (1U << 7)
#include "badge_reset.h"

static int calls;
static int sample_rc;

static int sample(void)
{
    calls++;
    return sample_rc;
}

int main(void)
{
    /* 自检总在 EN 关闭时执行。异常复位即便电压正常也不允许供电。 */
    const uint32_t allowed = RESET_PIN | RESET_POR | RESET_DEBUG |
                             RESET_SOFTWARE | RESET_LOW_POWER_WAKE;
    for (uint32_t cause = 0U; cause <= allowed; cause++) {
        if ((cause & ~allowed) != 0U) { continue; }
        calls = 0;
        sample_rc = 0;
        if (badge_start_check(cause, sample) != 0 || calls != 1) {
            fprintf(stderr, "正常复位或唤醒未放行 cause=0x%x\n", cause);
            return 1;
        }
        for (uint32_t bit = 1U; bit != 0U; bit <<= 1U) {
            if ((bit & allowed) != 0U) { continue; }
            calls = 0;
            if (badge_start_check(cause | bit, sample) != -ECANCELED || calls != 1) {
                fprintf(stderr, "混合故障判定错误 cause=0x%x\n", cause | bit);
                return 1;
            }
        }
        calls = 0;
        sample_rc = -ERANGE;
        if (badge_start_check(cause, sample) != -ERANGE || calls != 1) {
            fprintf(stderr, "电源自检失败仍放行 cause=0x%x\n", cause);
            return 1;
        }
    }
    puts("PASS: 软件复位、低功耗唤醒须通过自检，异常位或供电失败禁止上电");
    return 0;
}
