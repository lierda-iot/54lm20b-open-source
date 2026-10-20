#include <assert.h>
#include <stdio.h>
#include "nrf_sqspi_64mhz.c"

struct fake_pad host_pad;
static unsigned calls;
static nrfx_err_t next_error;
static nrf_sqspi_dev_cfg_t received;
static const nrf_sqspi_dev_cfg_t *received_pointer;
static nrf_sqspi_t instance;
static int user_context;
static void callback(void) {}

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
    puts("PASS: low-speed passthrough, 64 MHz sampling/BIAS, PM reapply and errors");
    return 0;
}
