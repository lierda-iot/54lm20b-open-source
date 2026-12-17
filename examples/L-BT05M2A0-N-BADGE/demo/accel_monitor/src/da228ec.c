#include "da228ec.h"

#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/util.h>

#define DA228EC_ADDRESS DT_REG_ADDR(DT_NODELABEL(badge_accel))
#define DA228EC_CHIP_ID_REG 0x01U
#define DA228EC_CHIP_ID 0x13U
#define DA228EC_DATA_REG 0x02U
#define DA228EC_RANGE_REG 0x0fU
#define DA228EC_RANGE_MASK GENMASK(1, 0)
#define DA228EC_RANGE_2G 0x00U
#define DA228EC_ODR_REG 0x10U
#define DA228EC_ODR_MASK GENMASK(3, 0)
#define DA228EC_ODR_15_63HZ 0x04U
#define DA228EC_MODE_REG 0x11U
#define DA228EC_MODE_MASK (BIT(7) | GENMASK(2, 0))
#define DA228EC_MODE_NORMAL_BW_ODR_DIV4 0x02U
#define DA228EC_LSB_PER_G 1024
#define DA228EC_MG_PER_G 1000

static const struct device *const sensor_bus = DEVICE_DT_GET(DT_NODELABEL(i2c21));

static int configure_reg(uint8_t reg, uint8_t mask, uint8_t value, bool *changed)
{
    uint8_t current;
    int result = i2c_reg_read_byte(sensor_bus, DA228EC_ADDRESS, reg, &current);

    if (result != 0 || (current & mask) == value) {
        return result;
    }
    uint8_t desired = (current & (uint8_t)~mask) | value;

    result = i2c_reg_write_byte(sensor_bus, DA228EC_ADDRESS, reg, desired);
    if (result != 0) {
        return result;
    }
    result = i2c_reg_read_byte(sensor_bus, DA228EC_ADDRESS, reg, &current);
    if (result != 0) {
        return result;
    }
    if ((current & mask) != value) {
        return -EIO;
    }
    *changed = true;
    return 0;
}

int da228ec_configure(bool *changed)
{
    uint8_t id;

    *changed = false;
    if (!device_is_ready(sensor_bus)) {
        return -ENODEV;
    }
    int result = i2c_reg_read_byte(sensor_bus, DA228EC_ADDRESS, DA228EC_CHIP_ID_REG, &id);

    if (result != 0) {
        return result;
    }
    if (id != DA228EC_CHIP_ID) {
        return -ENODEV;
    }
    result = configure_reg(DA228EC_RANGE_REG, DA228EC_RANGE_MASK, DA228EC_RANGE_2G, changed);
    if (result == 0) {
        result = configure_reg(DA228EC_ODR_REG, DA228EC_ODR_MASK, DA228EC_ODR_15_63HZ, changed);
    }
    if (result == 0) {
        result = configure_reg(DA228EC_MODE_REG, DA228EC_MODE_MASK,
                               DA228EC_MODE_NORMAL_BW_ODR_DIV4, changed);
    }
    return result;
}

static int32_t decode_mg(const uint8_t *axis)
{
    int32_t raw = sys_get_le16(axis) >> 4;

    if ((raw & BIT(11)) != 0) {
        raw -= (int32_t)BIT(12);
    }
    const int32_t scaled = raw * DA228EC_MG_PER_G;
    const int32_t half_lsb = DA228EC_LSB_PER_G / 2;

    return (scaled + (scaled < 0 ? -half_lsb : half_lsb)) / DA228EC_LSB_PER_G;
}

int da228ec_read(struct accel_axes *sample)
{
    uint8_t data[6];
    int result = i2c_burst_read(sensor_bus, DA228EC_ADDRESS, DA228EC_DATA_REG,
                               data, sizeof(data));

    if (result == 0) {
        *sample = (struct accel_axes) {
            .x = decode_mg(data),
            .y = decode_mg(data + 2),
            .z = decode_mg(data + 4),
        };
    }
    return result;
}
