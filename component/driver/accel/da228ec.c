/* DA228EC register sequence and scaling from BADGE gesture_recognition. */
#include "liot_accel.h"
#include "liot_accel_port.h"
#include <errno.h>

enum {
    CHIP_ID = 0x01, DATA_X = 0x02, RANGE = 0x0f, ODR = 0x10, MODE = 0x11,
    ID_DA228EC = 0x13, RANGE_4G = 1, ODR_125HZ = 7, BW_ODR_DIV4 = 2,
    SUSPEND = 0x80, COUNTS_PER_G = 512,
};

static int update(uint8_t reg, uint8_t mask, uint8_t bits)
{
    uint8_t value;
    int rc = liot_accel_port_read(reg, &value, 1);
    if (rc || (value & mask) == bits) return rc;
    rc = liot_accel_port_write(reg, (value & ~mask) | bits);
    if (rc) return rc;
    rc = liot_accel_port_read(reg, &value, 1);
    if (rc) return rc;
    return (value & mask) == bits ? 0 : -EIO;
}

int liot_accel_set_active(bool active)
{
    uint8_t id;
    int rc = liot_accel_port_read(CHIP_ID, &id, 1);
    if (rc) return rc;
    if (id != ID_DA228EC) return -ENODEV;
    if (!active) return update(MODE, SUSPEND, SUSPEND);
    rc = update(RANGE, 0x03, RANGE_4G);
    if (!rc) rc = update(ODR, 0x0f, ODR_125HZ);
    if (!rc) rc = update(MODE, SUSPEND | 0x07, BW_ODR_DIV4);
    return rc;
}

static int16_t decode_mg(const uint8_t *p)
{
    /* Top 12 bits of the little-endian sample, sign extended. */
    int raw = (p[1] << 4) | (p[0] >> 4);
    if (raw & 0x800) raw -= 4096;
    int half = COUNTS_PER_G / 2;
    return (raw * 1000 + (raw < 0 ? -half : half)) / COUNTS_PER_G;
}

int liot_accel_read(struct liot_accel_sample *sample)
{
    if (!sample) return -EINVAL;
    uint8_t data[6];
    int rc = liot_accel_port_read(DATA_X, data, sizeof(data));
    if (rc) return rc;
    *sample = (struct liot_accel_sample){
        decode_mg(data), decode_mg(data + 2), decode_mg(data + 4)
    };
    return 0;
}
