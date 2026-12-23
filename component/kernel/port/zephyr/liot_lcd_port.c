/* Zephyr/nRF sQSPI transport. Panel commands belong to the device driver. */
#include "liot_lcd_port.h"
#include "liot_lcdDev.h"
#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/mspi.h>
#include <zephyr/pm/device_runtime.h>
#include <zephyr/logging/log.h>
#if defined(CONFIG_OPENSDK_LCD_FREQ_HZ) && CONFIG_OPENSDK_LCD_FREQ_HZ == 64000000U
#include <nrf_sqspi.h>
#endif

LOG_MODULE_REGISTER(liot_lcd_port, LOG_LEVEL_INF);
K_MUTEX_DEFINE(lcd_port_mutex);
static const struct gpio_dt_spec lcd_rst = GPIO_DT_SPEC_GET(DT_ALIAS(lcd_rst), gpios);
static const struct device *mspi_dev = DEVICE_DT_GET(DT_NODELABEL(sqspi));
static const struct device *backlight_dev = DEVICE_DT_GET(DT_NODELABEL(pwm21));
static struct mspi_dev_id lcd_dev_id = {.dev_idx = 0};

#if CONFIG_OPENSDK_LCD_FREQ_HZ == 64000000U
static bool lcd_port_high_speed_enabled;

static void lcd_port_apply_high_speed_pads(void)
{
    /* P2 E0E1 pins are reserved for sQSPI; keep other P2 pins at S0S1/H0H1. */
    NRF_GPIOHSPADCTRL->BIAS =
        (2U << GPIOHSPADCTRL_BIAS_HSBIAS_Pos) |
        (1U << GPIOHSPADCTRL_BIAS_REPLICABIAS_Pos);
}

nrfx_err_t __real_nrf_sqspi_dev_cfg(const nrf_sqspi_t *qspi,
                                   const nrf_sqspi_dev_cfg_t *config,
                                   nrf_sqspi_callback_t callback, void *context);

/* NCS 3.4.0 rewrites sample_delay_cyc=1 on every transaction. Initialization
 * enables high speed below; this adapter in the same driver applies delay=0
 * under the existing MSPI lock after runtime resume, without private SDK data. */
nrfx_err_t __wrap_nrf_sqspi_dev_cfg(const nrf_sqspi_t *qspi,
                                   const nrf_sqspi_dev_cfg_t *config,
                                   nrf_sqspi_callback_t callback, void *context)
{
    if (config->sck_freq_khz <= 32000U) {
        return __real_nrf_sqspi_dev_cfg(qspi, config, callback, context);
    }
    if (config->sck_freq_khz != 64000U) {
        return NRFX_ERROR_INVALID_PARAM;
    }
    if (!lcd_port_high_speed_enabled) {
        return NRFX_ERROR_INVALID_STATE;
    }

    nrf_sqspi_dev_cfg_t high_speed = *config;
    high_speed.sample_sync = NRF_SQSPI_SAMPLE_SYNC_DELAY;
    high_speed.sample_delay_cyc = 0;
    lcd_port_apply_high_speed_pads();
    return __real_nrf_sqspi_dev_cfg(qspi, &high_speed, callback, context);
}
#endif


void liot_lcd_port_lock(void) { (void)k_mutex_lock(&lcd_port_mutex, K_FOREVER); }
void liot_lcd_port_unlock(void) { (void)k_mutex_unlock(&lcd_port_mutex); }
void liot_hal_lcd_delay_ms(uint32_t ms) { k_msleep(ms); }

static int select_mode(liot_lcd_handle_t h, bool quad)
{
    struct mspi_dev_cfg cfg = {
        .io_mode = quad ? MSPI_IO_MODE_QUAD_1_1_4 : MSPI_IO_MODE_SINGLE,
        .freq = quad ? h->config.interface.qspi.speed : h->config.interface.qspi.command_speed,
    };
    return mspi_dev_config(mspi_dev, &lcd_dev_id,
                           MSPI_DEVICE_CONFIG_IO_MODE | MSPI_DEVICE_CONFIG_FREQUENCY, &cfg);
}

int liot_lcd_port_open(liot_lcd_handle_t h)
{
#if defined(CONFIG_OPENSDK_LCD_FREQ_HZ) && CONFIG_OPENSDK_LCD_FREQ_HZ == 64000000U
    lcd_port_high_speed_enabled = false;
#else
    if (h->config.interface.qspi.speed > 32000000U) { return -ENOTSUP; }
#endif
    if (!device_is_ready(mspi_dev)) { return -ENODEV; }
    int ret = gpio_pin_configure_dt(&lcd_rst, GPIO_OUTPUT_INACTIVE);
    if (ret < 0) { return ret; }
    k_msleep(10);
    ret = gpio_pin_set_dt(&lcd_rst, 1);
    if (ret < 0) { return ret; }
    k_msleep(h->config.interface.rst.assert_ms);
    ret = gpio_pin_set_dt(&lcd_rst, 0);
    if (ret < 0) { return ret; }
    k_msleep(h->config.interface.rst.release_ms);
    struct mspi_dev_cfg cfg = {
        .freq = h->config.interface.qspi.command_speed,
        .io_mode = MSPI_IO_MODE_SINGLE,
        .data_rate = MSPI_DATA_RATE_SINGLE,
        .cpp = MSPI_CPP_MODE_0,
        .endian = MSPI_XFER_BIG_ENDIAN,
        .ce_polarity = MSPI_CE_ACTIVE_LOW,
    };
    ret = mspi_dev_config(mspi_dev, &lcd_dev_id, MSPI_DEVICE_CONFIG_ALL, &cfg);
    if (ret < 0) { return ret; }
#if defined(CONFIG_OPENSDK_LCD_FREQ_HZ) && CONFIG_OPENSDK_LCD_FREQ_HZ == 64000000U
    if (h->config.interface.qspi.speed == 64000000U) {
        lcd_port_apply_high_speed_pads();
        lcd_port_high_speed_enabled = true;
        LOG_INF("sQSPI 64 MHz enabled: sample_delay=0 BIAS=0x%x",
                (unsigned)NRF_GPIOHSPADCTRL->BIAS);
    }
#endif
    LOG_INF("Bus clocks: commands=%u Hz, pixels=%u Hz",
            h->config.interface.qspi.command_speed, h->config.interface.qspi.speed);
    return 0;
}

void liot_lcd_port_close(liot_lcd_handle_t h)
{
    /* Used for init rollback as well as normal close. */
    (void)liot_lcd_port_brightness(h, 0);
#if defined(CONFIG_OPENSDK_LCD_FREQ_HZ) && CONFIG_OPENSDK_LCD_FREQ_HZ == 64000000U
    lcd_port_high_speed_enabled = false;
#endif
}

int liot_lcd_port_begin(liot_lcd_handle_t h)
{
    (void)h;
    return pm_device_runtime_get(mspi_dev);
}

int liot_lcd_port_end(liot_lcd_handle_t h)
{
    int ret = select_mode(h, false);
    int pm = pm_device_runtime_put(mspi_dev);
    return ret < 0 ? ret : pm;
}

int liot_hal_lcd_transmit(liot_hal_lcd_handle_t h, const liot_lcd_packet_t *packet)
{
    if (!liot_lcd_internal_active(h) || !packet) { return -EBADF; }
    if ((!packet->data && packet->length) || !packet->command_length ||
        packet->command_length > 4 || !packet->address_length ||
        packet->address_length > 4) { return -EINVAL; }
    uint8_t aligned_command[32] __aligned(4);
    const void *data = packet->data;
    if (!packet->quad && packet->length) {
        if (packet->length > sizeof(aligned_command)) { return -EMSGSIZE; }
        memcpy(aligned_command, data, packet->length);
        data = aligned_command;
    } else if (packet->quad && ((uintptr_t)data & 3U)) { return -EINVAL; }
    int ret = select_mode(h, packet->quad);
    if (ret < 0) { return ret; }
    struct mspi_xfer_packet pkt = {
        .dir = MSPI_TX, .cmd = packet->instruction, .address = packet->address,
        .data_buf = (void *)data, .num_bytes = packet->length,
    };
    struct mspi_xfer xfer = {
        .async = false, .xfer_mode = MSPI_PIO, .tx_dummy = 0,
        .cmd_length = packet->command_length, .addr_length = packet->address_length,
        .hold_ce = false, .priority = 1, .packets = &pkt, .num_packet = 1, .timeout = 1000U,
    };
    return mspi_transceive(mspi_dev, &lcd_dev_id, &xfer);
}

int liot_lcd_port_brightness(liot_lcd_handle_t h, uint8_t percent)
{
    if (h->config.interface.blk.type == LIOT_LCD_NO_BACKLIGHT) { return percent ? -ENOTSUP : 0; }
    if (!device_is_ready(backlight_dev)) { return -ENODEV; }
    const uint32_t period = PWM_USEC(1000);
    uint32_t pulse = period * percent / 100U;
    /* Avoid the nrfx constant-output STOP path on affected boards.
     * Leave a 1 us low interval and preserve true off for shutdown. */
    if (IS_ENABLED(CONFIG_OPENSDK_LCD_PWM_KEEP_RUNNING_AT_MAX) && percent == 100U) {
        pulse = period - PWM_USEC(1);
        LOG_INF("Backlight max: PWM21 pulse=%u ns period=%u ns", pulse, period);
    }
    int err = pwm_set(backlight_dev, 0, period, pulse, PWM_POLARITY_NORMAL);
    if (err) {
        LOG_ERR("Backlight PWM failed: level=%u rc=%d", percent, err);
    }
    return err;
}
