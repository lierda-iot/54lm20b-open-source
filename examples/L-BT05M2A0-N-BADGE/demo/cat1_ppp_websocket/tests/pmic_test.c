#include <stdio.h>
#include <string.h>
#include "ws_supply.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL %d: %s\n", __LINE__, #expr); return 1; \
} } while (0)

static unsigned int s_step;
static int64_t s_clock;
static bool s_timeout;
static int s_read_error;
static uint8_t s_sys = 160, s_bat = 205, s_error, s_ntc;

/* 每个通道必须先清自己的完成位，然后发起测量。 */
static int fake_write(uint16_t reg, uint8_t value)
{
    static const uint16_t regs[] = {3, 0x503, 3, 0x500, 3, 0x502, 3, 0x507};
    static const uint8_t values[] = {8, 1, 1, 1, 4, 1, 128, 1};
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
    case 0x0511: *out = s_bat; break;
    case 0x0514: *out = s_sys; break;
    case 0x0513: *out = 116; break;
    case 0x0515: *out = 0x60; break;
    case 0x0519: *out = 170; break;
    case 0x051a: *out = 0xc0; break;
    case 0x0318: *out = 90; break;
    case 0x0319: *out = 0; break;
    case 0x0207: *out = 0x21; break;
    case 0x0333: *out = 0; return s_read_error;
    case 0x0334:
        *out = 0; break;
    case 0x0336: *out = s_error; break;
    case WS_NTC_STATUS: *out = s_ntc; break;
    default: return -EINVAL;
    }
    return 0;
}

static int64_t now(void) { return s_clock; }
static void wait_tick(void) { s_clock++; }

int main(void)
{
    /* 纯电池冷启动和调试复位各三组实测值，复用同一判据检查运行及关断复查。 */
    const int battery_samples[][3] = {
        {3970, 3966, 28489}, {3979, 3972, 28489}, {3975, 3972, 28489},
        {3970, 3972, 28489}, {3970, 3966, 28489}, {3970, 3972, 27697},
        {3818, 3779, 27697},
    };
    for (size_t i = 0; i < sizeof(battery_samples) / sizeof(battery_samples[0]); ++i) {
        struct measurement sample = {
            .battery_mv = battery_samples[i][0], .system_mv = battery_samples[i][1],
            .die_mc = battery_samples[i][2], .stop_mc = 109334,
            .vbus_mv = 0, .vbus = 0x0c, .complete = true,
        };
        CHECK(ws_assess_supply(&sample, true) == 0);
        CHECK(ws_assess_supply(&sample, false) == 0);
        const int residual_mv[] = {7, 15, 30};
        for (unsigned j = 0; j < 3; ++j) {
            sample.vbus_mv = residual_mv[j];
            CHECK(ws_assess_supply(&sample, false) == 0);
            CHECK(ws_assess_supply(&sample, true) == 0);
        }
    }

    /* 回放原状态，温度及 VBUS 实测值是用于交叉核对的模拟输入。 */
    struct measurement m = {.battery_mv = 4004, .system_mv = 3991, .vbus = 0x0c,
                            .die = 1, .die_mc = 25000, .stop_mc = 109334};
    CHECK(ws_assess_supply(&m, true) == -EAGAIN);
    CHECK(!should_recheck(&m, -EAGAIN, 0));
    m.complete = true;
    CHECK(should_recheck(&m, -EAGAIN, 0));
    CHECK(should_recheck(&m, -EAGAIN, 1));
    CHECK(!should_recheck(&m, -EAGAIN, 2));
    m.die = 0;
    CHECK(ws_assess_supply(&m, true) == 0);
    m.vbus = 0x08;
    CHECK(ws_assess_supply(&m, true) == 0);
    m.die = 1;
    CHECK(ws_assess_supply(&m, false) == -EAGAIN);
    m.vbus = 0x21;
    m.vbus_mv = 5100;
    m.battery_mv = 15;
    m.system_mv = 5130;
    CHECK(ws_assess_supply(&m, true) == -ERANGE);

    const struct pmic_io io = {fake_read, fake_write, now, wait_tick};
    CHECK(ws_sample_supply(&io, &m, true) == 0 && m.complete && s_step == 8);
    CHECK(m.die_mc == 25319 && m.stop_mc == 109334);
    CHECK(m.battery_mv == 4004 && m.system_mv == 3991 && m.vbus_mv == 5002);
    CHECK(strcmp(m.reason, "OK") == 0);
    struct measurement low = m;
    low.vbus = 0x09;
    low.vbus_mv = 2292;
    low.battery_mv = 3701;
    low.system_mv = 3679;
    CHECK(ws_assess_supply(&low, false) == 0);
    CHECK(strcmp(low.reason, "USB_WEAK") == 0);
    m.die_mc = m.stop_mc;
    CHECK(ws_assess_supply(&m, true) == -ERANGE);
    m.die_mc--;
    CHECK(ws_assess_supply(&m, true) == 0);
    m.die_mc = 25000;
    m.vbus_mv = 5500;
    CHECK(ws_assess_supply(&m, false) == -ERANGE);
    m.vbus_mv = 5499;
    CHECK(ws_assess_supply(&m, true) == 0);
    m.vbus_mv = 3599;
    CHECK(ws_assess_supply(&m, true) == -EAGAIN);
    m.vbus = 0x09;
    CHECK(ws_assess_supply(&m, true) == 0);
    m.system_mv = 3399;
    CHECK(ws_assess_supply(&m, false) == -ERANGE);
    m.system_mv = 3991;
    m.vbus_mv = 5000;
    m.vbus = 0;
    CHECK(ws_assess_supply(&m, true) == -EAGAIN);
    m.vbus = 0x21;
    m.battery_mv = 3600;
    m.system_mv = 3500;
    CHECK(ws_assess_supply(&m, true) == 0);
    m.battery_mv--;
    CHECK(ws_assess_supply(&m, true) == -ERANGE);
    m.battery_mv = m.system_mv = 3400;
    CHECK(ws_assess_supply(&m, false) == 0);
    m.system_mv--;
    CHECK(ws_assess_supply(&m, false) == -ERANGE);
    m.battery_mv = 4250;
    m.system_mv = 5350;
    CHECK(ws_assess_supply(&m, true) == 0);
    m.battery_mv++;
    CHECK(ws_assess_supply(&m, true) == -ERANGE);
    m.battery_mv--;
    m.system_mv++;
    CHECK(ws_assess_supply(&m, true) == -ERANGE);
    m.system_mv--;
    m.charge = 0x40;
    CHECK(ws_assess_supply(&m, true) == -EIO);
    m.charge = 0;
    m.error = 1;
    CHECK(ws_assess_supply(&m, true) == -EIO);

    s_step = 0;
    s_sys = 130;
    CHECK(ws_sample_supply(&io, &m, false) == -ERANGE && s_step == 2);
    CHECK(strcmp(m.reason, "VSYS_RANGE") == 0);
    s_step = 0;
    s_sys = 160;
    s_bat = 160;
    CHECK(ws_sample_supply(&io, &m, false) == -ERANGE && s_step == 4);
    CHECK(strcmp(m.reason, "VBAT_RANGE") == 0);
    s_step = 0;
    s_bat = 205;
    s_error = 0x20;
    CHECK(ws_sample_supply(&io, &m, true) == 0 && m.complete);
    CHECK(strcmp(m.reason, "CHARGE_TIMEOUT_RECHECKED") == 0);
    s_step = 0;
    s_ntc = 8;
    CHECK(ws_sample_supply(&io, &m, false) == -EIO && s_step == 6);
    s_step = 0;
    s_ntc = 0;
    s_error = 0x21;
    CHECK(ws_sample_supply(&io, &m, true) == -EIO);
    s_error = 0;
    s_step = 0;
    struct ws_voltage_window v = {0};
    for (unsigned int i = 0; i < 4; ++i) {
        CHECK(ws_track_voltage(&v, 3900 - 15 * (int)i, i) == WS_COLLECT);
    }
    CHECK(ws_track_voltage(&v, 3840, 4) == WS_FALLING);
    CHECK(ws_track_voltage(&v, 3800, 0) == WS_COLLECT);
    CHECK(ws_track_voltage(&v, 3901, 1) == WS_SETTLE);
    CHECK(ws_track_voltage(&v, 3699, 1) == WS_FALLING);
    s_timeout = true;
    CHECK(ws_sample_supply(&io, &m, true) == -ETIMEDOUT && !m.complete && s_clock == 20);
    s_step = 0;
    s_timeout = false;
    s_read_error = -EAGAIN;
    CHECK(ws_sample_supply(&io, &m, true) == -EAGAIN && !should_recheck(&m, -EAGAIN, 0));
    puts("PASS: nPM1300 四路 ADC、时序、超时、状态冲突复测、温度及电压保护");
    return 0;
}
