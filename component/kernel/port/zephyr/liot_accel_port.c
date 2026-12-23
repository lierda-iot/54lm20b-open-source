#include "liot_accel_port.h"
#include <errno.h>
#include <zephyr/drivers/i2c.h>

/* Share the existing TWIM device and its lock. Do not change codec pinctrl. */
static const struct i2c_dt_spec accel = I2C_DT_SPEC_GET(DT_ALIAS(liot_accel));

int liot_accel_port_read(uint8_t reg, uint8_t *data, size_t count)
{
    if (!i2c_is_ready_dt(&accel)) return -ENODEV;
    return i2c_burst_read_dt(&accel, reg, data, count);
}

int liot_accel_port_write(uint8_t reg, uint8_t value)
{
    if (!i2c_is_ready_dt(&accel)) return -ENODEV;
    return i2c_reg_write_byte_dt(&accel, reg, value);
}
