#include "liot_pmic_port.h"
#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/drivers/mfd/npm13xx.h>
#include <zephyr/sys/util.h>

#define PMIC_NODE DT_ALIAS(liot_pmic)
BUILD_ASSERT(DT_NODE_HAS_COMPAT_STATUS(PMIC_NODE, nordic_npm1300, okay),
             "liot-pmic must select an enabled nPM1300");
BUILD_ASSERT(!DT_NODE_HAS_PROP(PMIC_NODE, host_int_gpios),
             "The power key poller requires exclusive access to latched events");
static const struct device *const pmic = DEVICE_DT_GET(PMIC_NODE);

int liot_pmic_port_read(uint8_t base, uint8_t offset, uint8_t *value)
{
    if (!device_is_ready(pmic))
    {
        return -ENODEV;
    }
    return mfd_npm13xx_reg_read(pmic, base, offset, value);
}

int liot_pmic_port_read_burst(uint8_t base, uint8_t offset, uint8_t *values, size_t len)
{
    if (!device_is_ready(pmic))
    {
        return -ENODEV;
    }
    return mfd_npm13xx_reg_read_burst(pmic, base, offset, values, len);
}

int liot_pmic_port_write(uint8_t base, uint8_t offset, uint8_t value)
{
    if (!device_is_ready(pmic))
    {
        return -ENODEV;
    }
    return mfd_npm13xx_reg_write(pmic, base, offset, value);
}
