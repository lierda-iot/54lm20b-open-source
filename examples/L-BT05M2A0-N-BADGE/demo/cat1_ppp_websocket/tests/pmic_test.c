#include <stdio.h>
#include "badge_pmic.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL %d: %s\n", __LINE__, #expr); return 1; \
} } while (0)

static unsigned int s_step;
static int64_t s_clock;
static bool s_timeout;
static int s_read_error;

/* 每个通道必须先清自己的完成位，然后发起测量。 */
static int fake_write(uint16_t reg, uint8_t value)
{
    static const uint16_t regs[] = {3, 0x500, 3, 0x503, 3, 0x502, 3, 0x507};
    static const uint8_t values[] = {1, 1, 8, 1, 4, 1, 128, 1};
    if (s_step >= sizeof(values) || regs[s_step] != reg || values[s_step] != value) {
        return -EINVAL;
    }
    s_step++;
    return 0;
}

static int fake_read(uint16_t reg, uint8_t *out)
{
    switch (reg) {
    case 0x0002: *out = s_timeout ? 0x7f : 0xff; break;
    case 0x0509: *out = 0; break;
    case 0x0511: *out = 205; break;
    case 0x0514: *out = 160; break;
    case 0x0513: *out = 116; break;
    case 0x0515: *out = 0x60; break;
    case 0x0519: *out = 170; break;
    case 0x051a: *out = 0xc0; break;
    case 0x0318: *out = 90; break;
    case 0x0319: *out = 0; break;
    case 0x0207: *out = 0x21; break;
    case 0x0333: *out = 0; return s_read_error;
    case 0x0334:
    case 0x0336: *out = 0; break;
    default: return -EINVAL;
    }
    return 0;
}

static int64_t now(void) { return s_clock; }
static void wait_tick(void) { s_clock++; }

int main(void)
{
    /* 回放原状态，温度及 VBUS 实测值是用于交叉核对的模拟输入。 */
    struct measurement m = {.battery_mv = 4004, .system_mv = 3991, .vbus = 0x0c,
                            .die = 1, .die_mc = 25000, .stop_mc = 109334};
    CHECK(assess_supply(&m, true) == -EAGAIN);
    CHECK(!should_recheck(&m, -EAGAIN, 0));
    m.complete = true;
    CHECK(should_recheck(&m, -EAGAIN, 0));
    CHECK(should_recheck(&m, -EAGAIN, 1));
    CHECK(!should_recheck(&m, -EAGAIN, 2));
    m.die = 0;
    CHECK(assess_supply(&m, true) == -EAGAIN);
    m.vbus = 0x08;
    CHECK(assess_supply(&m, true) == 0);
    m.die = 1;
    CHECK(assess_supply(&m, false) == -EAGAIN);
    m.vbus = 0x21;
    m.vbus_mv = 5100;
    m.battery_mv = 15;
    m.system_mv = 5130;
    CHECK(assess_supply(&m, true) == -ERANGE);

    const struct pmic_io io = {fake_read, fake_write, now, wait_tick};
    CHECK(sample_supply(&io, &m, true) == 0 && m.complete && s_step == 8);
    CHECK(m.die_mc == 25319 && m.stop_mc == 109334);
    CHECK(m.battery_mv == 4004 && m.system_mv == 3991 && m.vbus_mv == 5002);
    m.die_mc = m.stop_mc;
    CHECK(assess_supply(&m, true) == -ERANGE);
    m.die_mc--;
    CHECK(assess_supply(&m, true) == 0);
    m.die_mc = 25000;
    m.vbus_mv = 5500;
    CHECK(assess_supply(&m, false) == -ERANGE);
    m.vbus_mv = 5499;
    CHECK(assess_supply(&m, true) == 0);
    m.vbus_mv = 3599;
    CHECK(assess_supply(&m, true) == -ERANGE);
    m.vbus_mv = 5000;
    m.vbus = 0;
    CHECK(assess_supply(&m, true) == -EAGAIN);
    m.vbus = 0x21;
    m.battery_mv = 3600;
    m.system_mv = 3500;
    CHECK(assess_supply(&m, true) == 0);
    m.battery_mv--;
    CHECK(assess_supply(&m, true) == -ERANGE);
    m.battery_mv = m.system_mv = 3400;
    CHECK(assess_supply(&m, false) == 0);
    m.system_mv--;
    CHECK(assess_supply(&m, false) == -ERANGE);
    m.battery_mv = 4250;
    m.system_mv = 5350;
    CHECK(assess_supply(&m, true) == 0);
    m.battery_mv++;
    CHECK(assess_supply(&m, true) == -ERANGE);
    m.battery_mv--;
    m.system_mv++;
    CHECK(assess_supply(&m, true) == -ERANGE);
    m.system_mv--;
    m.charge = 0x40;
    CHECK(assess_supply(&m, true) == -EIO);
    m.charge = 0;
    m.error = 1;
    CHECK(assess_supply(&m, true) == -EIO);

    s_step = 0;
    s_timeout = true;
    CHECK(sample_supply(&io, &m, true) == -ETIMEDOUT && !m.complete && s_clock == 20);
    s_step = 0;
    s_timeout = false;
    s_read_error = -EAGAIN;
    CHECK(sample_supply(&io, &m, true) == -EAGAIN && !should_recheck(&m, -EAGAIN, 0));
    puts("PASS: nPM1300 四路 ADC、时序、超时、状态冲突复测、温度及电压保护");
    return 0;
}
