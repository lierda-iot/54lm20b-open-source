#include "liot_pmic.h"
#include "liot_pmic_port.h"
#include <errno.h>
#include <stddef.h>

/* nPM1300 PS: MAIN, SYSREG and SHIP. Do not clear watchdog/charger events. */
#define MAIN_BASE           0x00U
#define KEY_EVENTS          0x12U
#define KEY_CLEAR           0x13U
#define KEY_PRESS           0x01U
#define KEY_RELEASE         0x02U
#define KEY_SHIP_EXIT       0x04U
#define VBUS_EVENTS         0x16U
#define VBUS_CLEAR          0x17U
#define VBUS_DETECTED       0x01U
#define VBUS_REMOVED        0x02U
#define SYSREG_BASE         0x02U
#define VBUS_STATUS         0x07U
#define VBUS_PRESENT        0x01U
#define SHIP_BASE           0x0bU
#define TASK_ENTER_SHIP     0x02U
#define SHPHLD_STATUS       0x05U
#define SHPHLD_HIGH         0x01U
#define ERRLOG_BASE         0x0eU
#define RSTCAUSE            0x03U
#define SHIP_MODE_EXIT      0x01U

int liot_pmic_read_ship_exit(bool *ship_exit)
{
    if (!ship_exit)
    {
        return -EINVAL;
    }
    uint8_t cause;
    int ret = liot_pmic_port_read(ERRLOG_BASE, RSTCAUSE, &cause);
    if (!ret)
    {
        *ship_exit = (cause & SHIP_MODE_EXIT) != 0;
    }
    return ret;
}

static int read_levels(struct liot_pmic_inputs *inputs)
{
    uint8_t key, vbus;
    int ret = liot_pmic_port_read(SHIP_BASE, SHPHLD_STATUS, &key);
    if (!ret)
    {
        ret = liot_pmic_port_read(SYSREG_BASE, VBUS_STATUS, &vbus);
    }
    if (!ret)
    {
        inputs->key_down = !(key & SHPHLD_HIGH);
        inputs->vbus_present = (vbus & VBUS_PRESENT) != 0;
    }
    return ret;
}

int liot_pmic_read_inputs(struct liot_pmic_inputs *inputs)
{
    if (!inputs)
    {
        return -EINVAL;
    }
    uint8_t key, vbus;
    int ret = read_levels(inputs);
    if (!ret)
    {
        ret = liot_pmic_port_read(MAIN_BASE, KEY_EVENTS, &key);
    }
    if (!ret)
    {
        ret = liot_pmic_port_read(MAIN_BASE, VBUS_EVENTS, &vbus);
    }
    if (ret)
    {
        return ret;
    }

    inputs->key_released = (key & KEY_RELEASE) != 0;
    inputs->key_wake = (key & KEY_SHIP_EXIT) != 0;
    inputs->vbus_detected = (vbus & VBUS_DETECTED) != 0;
    inputs->vbus_removed = (vbus & VBUS_REMOVED) != 0;

    /* Discard stale removals on a new connection. Keep a real removal
     * latched while on battery, even if another transaction fails. */
    if (inputs->vbus_removed && inputs->vbus_present)
    {
        ret = liot_pmic_port_write(MAIN_BASE, VBUS_CLEAR, VBUS_REMOVED);
        if (!ret)
        {
            ret = read_levels(inputs);
        }
    }
    key &= KEY_PRESS | KEY_RELEASE | KEY_SHIP_EXIT;
    if (!ret && key)
    {
        ret = liot_pmic_port_write(MAIN_BASE, KEY_CLEAR, key);
    }
    return ret;
}

int liot_pmic_enter_ship(void)
{
    /* The MFD applies SHPHLDCONFIG and TASKSHPHLDCFGSTROBE during init. */
    struct liot_pmic_inputs inputs;
    int ret = read_levels(&inputs);
    if (ret)
    {
        return ret;
    }
    if (inputs.key_down || inputs.vbus_present)
    {
        return -EBUSY;
    }
    /* Distinguish a brief USB wake (even if unplugged before boot) from
     * K1. Clear only the old insertion, never the removal notification. */
    ret = liot_pmic_port_write(MAIN_BASE, VBUS_CLEAR, VBUS_DETECTED);
    if (ret)
    {
        return ret;
    }
    return liot_pmic_port_write(SHIP_BASE, TASK_ENTER_SHIP, 1U);
}
