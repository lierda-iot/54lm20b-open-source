/* nRF54L sQSPI v1.2.1 high-speed configuration for the LCD-only controller.
 * NCS 3.4.0's MSPI adapter fixes sample_delay_cyc at 1 and does not set BIAS.
 * Link wrapping applies this fix under the existing MSPI lock, after runtime
 * resume, before configuring each transaction. No private driver data access.
 */
#include <nrf_sqspi.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(lcd_sqspi_hs, LOG_LEVEL_INF);

nrfx_err_t __real_nrf_sqspi_dev_cfg(const nrf_sqspi_t *qspi,
                                   const nrf_sqspi_dev_cfg_t *config,
                                   nrf_sqspi_callback_t callback, void *context);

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

    nrf_sqspi_dev_cfg_t high_speed = *config;
    high_speed.sample_sync = NRF_SQSPI_SAMPLE_SYNC_DELAY;
    high_speed.sample_delay_cyc = 0;
    /* Nordic nRF54L porting guide: E0E1 pins, higher slew + replica bias.
     * P2 E0E1 must be reserved for sQSPI; LCD RST stays standard drive.
     * Apply again after any runtime resume, rather than only at boot. */
    NRF_GPIOHSPADCTRL->BIAS =
        (2U << GPIOHSPADCTRL_BIAS_HSBIAS_Pos) |
        (1U << GPIOHSPADCTRL_BIAS_REPLICABIAS_Pos);

    nrfx_err_t err = __real_nrf_sqspi_dev_cfg(qspi, &high_speed, callback, context);
    static bool reported;
    if (err == NRFX_SUCCESS && !reported) {
        LOG_INF("sQSPI high-speed: SCK=64000000 Hz sample_delay=0 BIAS=0x%x",
                (unsigned)NRF_GPIOHSPADCTRL->BIAS);
        reported = true;
    }
    return err;
}
