#include <assert.h>
#include <stdio.h>
#include "liot_lcd.c"
#include "liot_lcd_port.c"
#include "liot_lcdDev_GC9B72.c"
#include "lcd_board.c"

const struct device host_device = {0};
struct fake_pad host_pad;
static unsigned calls;
static nrfx_err_t next_error;
static nrf_sqspi_dev_cfg_t received;
static const nrf_sqspi_dev_cfg_t *received_pointer;
static nrf_sqspi_t instance;
static int user_context;
static void callback(void) {}
static int bus_config_error;

int pm_device_runtime_get(const struct device *dev) { (void)dev; return 0; }
int pm_device_runtime_put(const struct device *dev) { (void)dev; return 0; }
int mspi_dev_config(const struct device *dev, const struct mspi_dev_id *id,
                    int mask, const struct mspi_dev_cfg *cfg)
{
    (void)dev; (void)id;
    assert((mask == MSPI_DEVICE_CONFIG_ALL || mask ==
           (MSPI_DEVICE_CONFIG_IO_MODE | MSPI_DEVICE_CONFIG_FREQUENCY)) &&
           cfg->freq == 8000000);
    return bus_config_error;
}
int mspi_transceive(const struct device *dev, const struct mspi_dev_id *id,
                    const struct mspi_xfer *xfer)
{
    (void)dev; (void)id; (void)xfer;
    assert(lcd_port_high_speed_enabled && host_pad.BIAS == 6);
    return 0;
}

nrfx_err_t __real_nrf_sqspi_dev_cfg(const nrf_sqspi_t *qspi,
                                   const nrf_sqspi_dev_cfg_t *config,
                                   nrf_sqspi_callback_t cb, void *context)
{
    assert(qspi == &instance && cb == callback && context == &user_context);
    received_pointer = config;
    received = *config;
    ++calls;
    return next_error;
}

int main(void)
{
    nrf_sqspi_dev_cfg_t config = {.sck_freq_khz = 8000, .sample_sync = 1,
                                 .sample_delay_cyc = 1, .csn_pin = 69,
                                 .mspi_lines = 4};
    for (unsigned rate = 8000; rate <= 32000; rate *= 2) {
        config.sck_freq_khz = rate;
        assert(__wrap_nrf_sqspi_dev_cfg(&instance, &config, callback, &user_context) == 0);
        assert(received_pointer == &config && received.sample_delay_cyc == 1);
        assert(host_pad.BIAS == 0);
    }
    config.sck_freq_khz = 64000;
    assert(__wrap_nrf_sqspi_dev_cfg(&instance, &config, callback, &user_context) ==
           NRFX_ERROR_INVALID_STATE);
    assert(host_pad.BIAS == 0 && calls == 3);
    bus_config_error = -EIO;
    assert(board_lcd_init() == -EIO);
    assert(!lcd_port_high_speed_enabled && host_pad.BIAS == 0);
    bus_config_error = 0;
    assert(board_lcd_init() == 0);
    assert(lcd_port_high_speed_enabled && host_pad.BIAS == 6);
    for (unsigned resume = 0; resume < 2; ++resume) {
        host_pad.BIAS = 0; /* Emulate losing pad state across runtime PM. */
        assert(__wrap_nrf_sqspi_dev_cfg(&instance, &config, callback, &user_context) == 0);
        assert(host_pad.BIAS == 6 && received.sample_delay_cyc == 0);
        assert(received.sample_sync == NRF_SQSPI_SAMPLE_SYNC_DELAY);
        assert(received.sck_freq_khz == 64000 && received.csn_pin == 69);
        assert(received.mspi_lines == 4 && config.sample_delay_cyc == 1);
    }
    next_error = 123;
    assert(__wrap_nrf_sqspi_dev_cfg(&instance, &config, callback, &user_context) == 123);
    assert(calls == 6);
    config.sck_freq_khz = 51000;
    assert(__wrap_nrf_sqspi_dev_cfg(&instance, &config, callback, &user_context) ==
           NRFX_ERROR_INVALID_PARAM);
    assert(calls == 6);
    puts("PASS: init-gated 64 MHz, low-speed passthrough, PM reapply and errors");
    return 0;
}
