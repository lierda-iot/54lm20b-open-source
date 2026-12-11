#include "liot_lcd_port.h"
#include <errno.h>
#include <limits.h>
#include <string.h>

static struct liot_lcd_context display;

bool liot_lcd_internal_active(liot_lcd_handle_t handle)
{
    return handle == &display && display.active;
}

static bool ready(liot_lcd_handle_t handle)
{
    return liot_lcd_internal_active(handle) && display.ready;
}

static int validate_config(const liot_lcd_config_t *cfg)
{
    if (!cfg || !cfg->lcdDev) { return -EINVAL; }
    const liot_hal_lcdDev_t *dev = cfg->lcdDev;
    if (!dev->func.init || !dev->func.fill || !dev->func.full ||
        !dev->info.width || !dev->info.height || dev->info.width > INT16_MAX ||
        dev->info.height > INT16_MAX || cfg->interface.blk.initial_level > 100) {
        return -EINVAL;
    }
    if (cfg->interface.type != LIOT_LCD_INTERFACE_QSPI ||
        !(dev->info.interface & cfg->interface.type) || !cfg->interface.qspi.sync ||
        dev->info.color_depth != LIOT_LCD_COLOR_RGB565 ||
        dev->info.direction != LIOT_LCD_DIR_0_ANGLE ||
        cfg->interface.blk.type > LIOT_LCD_BACKLIGHT_PWM) { return -ENOTSUP; }
    uint32_t speed = cfg->interface.qspi.speed;
    if (speed != 8000000U && speed != 16000000U && speed != 32000000U &&
        speed != 64000000U) { return -EINVAL; }
    uint32_t cmd = cfg->interface.qspi.command_speed;
    if (cmd && cmd != 8000000U && cmd != 16000000U && cmd != 32000000U) {
        return -EINVAL;
    }
    return 0;
}

/* Called under the API lock; command callbacks need the same PM/bus scope as writes. */
static int set_brightness_locked(liot_lcd_handle_t handle, uint8_t percent)
{
    const liot_lcd_Device_func_t *ops = &handle->config.lcdDev->func;
    if (!ops->set_brightness)
    {
        return liot_lcd_port_brightness(handle, percent);
    }
    int ret = liot_lcd_port_begin(handle);
    if (ret == 0)
    {
        ret = ops->set_brightness(handle, percent);
        int end = liot_lcd_port_end(handle);
        if (ret == 0)
        {
            ret = end;
        }
    }
    return ret;
}

int liot_lcd_init_ex(const liot_lcd_config_t *cfg, liot_lcd_handle_t *out)
{
    if (!out) { return -EINVAL; }
    *out = NULL;
    int ret = validate_config(cfg);
    if (ret < 0) { return ret; }
    liot_lcd_port_lock();
    if (display.active) { liot_lcd_port_unlock(); return -EBUSY; }
    memset(&display, 0, sizeof(display));
    display.config = *cfg;
    if (!display.config.interface.qspi.command_speed) {
        display.config.interface.qspi.command_speed = cfg->interface.qspi.speed == 64000000U ?
                                                      8000000U : cfg->interface.qspi.speed;
    }
    display.active = true;
    ret = liot_lcd_port_open(&display);
    if (ret == 0) {
        ret = liot_lcd_port_begin(&display);
        if (ret == 0) {
            ret = cfg->lcdDev->func.init(&display);
            int end = liot_lcd_port_end(&display);
            if (ret == 0) { ret = end; }
        }
    }
    if (ret == 0) {
        ret = set_brightness_locked(&display, cfg->interface.blk.initial_level);
    }
    if (ret < 0) {
        liot_lcd_port_close(&display);
        display.active = false;
    } else {
        display.ready = true;
        display.brightness = cfg->interface.blk.initial_level;
        *out = &display;
    }
    liot_lcd_port_unlock();
    return ret;
}

liot_lcd_handle_t liot_lcd_init(const liot_lcd_config_t *cfg)
{
    liot_lcd_handle_t handle;
    return liot_lcd_init_ex(cfg, &handle) == 0 ? handle : NULL;
}

int liot_lcd_close(liot_lcd_handle_t handle)
{
    liot_lcd_port_lock();
    if (!ready(handle)) { liot_lcd_port_unlock(); return -EBADF; }
    int ret = set_brightness_locked(handle, 0);
    if (ret == 0) {
        liot_lcd_port_close(handle);
        display.active = display.ready = false;
    }
    liot_lcd_port_unlock();
    return ret;
}

const liot_lcd_Device_info_t *liot_lcd_get_info(liot_lcd_handle_t handle)
{
    liot_lcd_port_lock();
    const liot_lcd_Device_info_t *info = ready(handle) ? &handle->config.lcdDev->info : NULL;
    liot_lcd_port_unlock();
    return info;
}

uint32_t liot_lcd_get_frequency(liot_lcd_handle_t handle)
{
    liot_lcd_port_lock();
    uint32_t hz = ready(handle) ? handle->config.interface.qspi.speed : 0;
    liot_lcd_port_unlock();
    return hz;
}

static int check_area(liot_lcd_handle_t handle, const liot_lcd_area_t *area)
{
    if (!ready(handle)) { return -EBADF; }
    const liot_lcd_Device_info_t *info = &handle->config.lcdDev->info;
    if (!area || area->x1 < 0 || area->y1 < 0 || area->x2 < area->x1 ||
        area->y2 < area->y1 || area->x2 >= info->width || area->y2 >= info->height) {
        return -EINVAL;
    }
    return 0;
}

int liot_lcd_write_area_strided(liot_lcd_handle_t handle, const liot_lcd_area_t *area,
                                 const uint16_t *pixels, uint16_t stride,
                                 uint16_t solid, bool swap)
{
    liot_lcd_port_lock();
    int ret = check_area(handle, area);
    if (ret == 0 && pixels && stride < area->x2 - area->x1 + 1) { ret = -EINVAL; }
    if (ret == 0 && pixels && (swap || stride != area->x2 - area->x1 + 1) &&
        !handle->config.lcdDev->func.write_strided) { ret = -ENOTSUP; }
    if (ret == 0) {
        ret = liot_lcd_port_begin(handle);
        if (ret == 0) {
            const liot_lcd_Device_func_t *ops = &handle->config.lcdDev->func;
            if (!pixels) {
                ret = ops->full(handle, area->x1, area->y1, area->x2, area->y2, solid);
            } else if (swap || stride != area->x2 - area->x1 + 1) {
                ret = ops->write_strided(handle, area, pixels, stride, swap);
            } else {
                ret = ops->fill(handle, area->x1, area->y1, area->x2, area->y2, pixels);
            }
            int end = liot_lcd_port_end(handle);
            if (ret == 0) { ret = end; }
        }
    }
    liot_lcd_port_unlock();
    return ret;
}

int liot_lcd_write_area(liot_lcd_handle_t h, const liot_lcd_area_t *a,
                         const uint16_t *p, uint16_t solid, bool swap)
{
    uint16_t stride = a && a->x2 >= a->x1 ? (int32_t)a->x2 - a->x1 + 1 : 0;
    return liot_lcd_write_area_strided(h, a, p, stride, solid, swap);
}

int liot_lcd_write(liot_lcd_handle_t h, uint16_t sx, uint16_t sy,
                    uint16_t ex, uint16_t ey, const void *pixels)
{
    if (!pixels || sx > INT16_MAX || sy > INT16_MAX || ex > INT16_MAX || ey > INT16_MAX) {
        return -EINVAL;
    }
    const liot_lcd_area_t area = {sx, sy, ex, ey};
    return liot_lcd_write_area(h, &area, pixels, 0, false);
}

int liot_lcd_clear_screen(liot_lcd_handle_t handle, uint16_t color)
{
    const liot_lcd_Device_info_t *info = liot_lcd_get_info(handle);
    if (!info) { return -EBADF; }
    const liot_lcd_area_t full = {0, 0, info->width - 1, info->height - 1};
    return liot_lcd_write_area(handle, &full, NULL, color, false);
}

int liot_lcd_set_brightness(liot_lcd_handle_t handle, uint8_t percent)
{
    liot_lcd_port_lock();
    int ret = !ready(handle) ? -EBADF : percent > 100 ? -EINVAL :
              set_brightness_locked(handle, percent);
    if (ret == 0) { handle->brightness = percent; }
    liot_lcd_port_unlock();
    return ret;
}

uint8_t liot_lcd_get_brightness(liot_lcd_handle_t handle)
{
    liot_lcd_port_lock();
    uint8_t level = ready(handle) ? handle->brightness : 0;
    liot_lcd_port_unlock();
    return level;
}

static int control(liot_lcd_handle_t h, unsigned action, bool enable)
{
    liot_lcd_port_lock();
    int ret = ready(h) ? 0 : -EBADF;
    const liot_lcd_Device_func_t *ops = ret == 0 ? &h->config.lcdDev->func : NULL;
    if (ops && ((action == 0 && !ops->display_on) || (action == 1 && !ops->sleep_in) ||
                (action == 2 && !ops->refresh))) { ret = -ENOTSUP; }
    if (ret == 0) {
        ret = liot_lcd_port_begin(h);
        if (ret == 0) {
            ret = action == 0 ? ops->display_on(h, enable) :
                  action == 1 ? ops->sleep_in(h, enable) : ops->refresh(h);
            int end = liot_lcd_port_end(h);
            if (ret == 0) { ret = end; }
        }
    }
    liot_lcd_port_unlock();
    return ret;
}
int liot_lcd_display_on(liot_lcd_handle_t h) { return control(h, 0, true); }
int liot_lcd_display_off(liot_lcd_handle_t h) { return control(h, 0, false); }
int liot_lcd_sleep_in(liot_lcd_handle_t h) { return control(h, 1, true); }
int liot_lcd_sleep_out(liot_lcd_handle_t h) { return control(h, 1, false); }
int liot_lcd_refresh(liot_lcd_handle_t h) { return control(h, 2, false); }
