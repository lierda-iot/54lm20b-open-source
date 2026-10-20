#include "gc9b72.h"

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/mspi.h>
#include <zephyr/logging/log.h>
#include <zephyr/pm/device_runtime.h>
#if defined(CONFIG_OPENSDK_LCD_FREQ_HZ) && CONFIG_OPENSDK_LCD_FREQ_HZ == 64000000U
#include <nrf_sqspi.h>
#endif

LOG_MODULE_REGISTER(gc9b72, LOG_LEVEL_INF);

#define GC9B72_XFER_TIMEOUT_MS 1000U
#if defined(CONFIG_OPENSDK_LCD_FREQ_HZ)
#define GC9B72_MSPI_FREQ_HZ CONFIG_OPENSDK_LCD_FREQ_HZ
#else
#define GC9B72_MSPI_FREQ_HZ 32000000U
#endif
/* Keep panel setup/register transactions conservative during 64 MHz tests. */
#define GC9B72_COMMAND_FREQ_HZ \
    (GC9B72_MSPI_FREQ_HZ > 32000000U ? 8000000U : GC9B72_MSPI_FREQ_HZ)
/* Match LVGL's draw buffer: one normal flush needs only one RAMWR. */
#define GC9B72_FLUSH_CHUNK_LINES DISP_BUF_LINES
static uint8_t current_brightness;

#if GC9B72_MSPI_FREQ_HZ == 64000000U
static bool gc9b72_high_speed_enabled;

static void gc9b72_apply_high_speed_pads(void)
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
    if (!gc9b72_high_speed_enabled) {
        return NRFX_ERROR_INVALID_STATE;
    }

    nrf_sqspi_dev_cfg_t high_speed = *config;
    high_speed.sample_sync = NRF_SQSPI_SAMPLE_SYNC_DELAY;
    high_speed.sample_delay_cyc = 0;
    gc9b72_apply_high_speed_pads();
    return __real_nrf_sqspi_dev_cfg(qspi, &high_speed, callback, context);
}
#endif


/* --- GPIO pins from device tree --- */
static const struct gpio_dt_spec lcd_rst =
    GPIO_DT_SPEC_GET(DT_ALIAS(lcd_rst), gpios);

/* --- PWM backlight (PWM21 ch0, P3.4) --- */
static const struct device *backlight_dev =
    DEVICE_DT_GET(DT_NODELABEL(pwm21));

/* --- sQSPI (MSPI) device --- */
static const struct device *mspi_dev =
    DEVICE_DT_GET(DT_NODELABEL(sqspi));

/* --- MSPI device config for GC9B72 --- */
static struct mspi_dev_id gc9b72_dev_id = {
    .dev_idx = 0,
};

/* --- Frame buffer (32-bit aligned for sQSPI) --- */
/* Stage wire-order bytes, including flushes starting at an odd pixel offset. */
static uint8_t pixel_buf[DISP_HOR_RES * GC9B72_FLUSH_CHUNK_LINES * 2U]
    __aligned(4);

/* --- Init command structure --- */
struct gc9b72_cmd {
    uint8_t cmd;
    uint8_t data_len;
    uint8_t data[32];
    uint16_t delay_ms;
};

static const struct gc9b72_cmd init_sequence[] = {
    {0xFE, 0, {}, 0},
    {0xEF, 0, {}, 0},
    {0x80, 1, {0x19}, 0},
    {0x82, 1, {0x09}, 0},
    {0x83, 1, {0x03}, 0},
    {0x88, 1, {0x00}, 0},
    {0x89, 1, {0x38}, 0},
    {0x8A, 1, {0x40}, 0},
    {0x8B, 1, {0x0A}, 0},
    {0x8C, 1, {0x00}, 0},
    {0x81, 1, {0xFF}, 0},
    {0x84, 1, {0xFF}, 0},
    {0x85, 1, {0xFF}, 0},
    {0x86, 1, {0xFF}, 0},
    {0x87, 1, {0xFF}, 0},
    {0x8E, 1, {0xFF}, 0},
    {0x8F, 1, {0xFF}, 0},
    {0x98, 1, {0x3E}, 0},
    {0x99, 1, {0x3E}, 0},
    {0x7D, 1, {0x72}, 0},
    {0x70, 10, {0x02, 0x03, 0x03, 0x06, 0x03, 0x03, 0x09, 0x07,
                 0x09, 0x03}, 0},
    {0x90, 4, {0x06, 0x06, 0x01, 0x01}, 0},
    {0x93, 3, {0x02, 0xFF, 0x00}, 0},
    {0xCB, 1, {0x02}, 0},
    {0xFB, 2, {0x00, 0x00}, 0},
    {0xF6, 1, {0xC0}, 0},
    {0x6C, 7, {0x00, 0x00, 0x22, 0x00, 0xCC, 0x04, 0x58}, 0},
    {0xAA, 2, {0x0B, 0x00}, 0},
    {0xEC, 1, {0x07}, 0},
    {0xF9, 1, {0x40}, 0},
    {0xEB, 2, {0x01, 0x67}, 0},
    {0x74, 6, {0x01, 0x60, 0x00, 0x00, 0x00, 0x00}, 0},
    {0xB5, 3, {0x14, 0x14, 0x14}, 0},
    {0x6E, 32, {0x0B, 0x0B, 0x09, 0x09, 0x13, 0x13, 0x11, 0x11,
                0x16, 0x15, 0x01, 0x04, 0x00, 0x0D, 0x1D, 0x00,
                0x00, 0x1D, 0x0D, 0x00, 0x04, 0x08, 0x15, 0x16,
                0x12, 0x12, 0x14, 0x14, 0x0A, 0x0A, 0x0C, 0x0C}, 0},
    {0x60, 4, {0x38, 0x1C, 0x13, 0x56}, 0},
    {0x61, 4, {0xF8, 0x0A, 0x13, 0x56}, 0},
    {0x62, 4, {0xF8, 0x0B, 0x13, 0x56}, 0},
    {0x63, 4, {0x38, 0x1C, 0x13, 0x56}, 0},
    {0x64, 6, {0x38, 0x20, 0x72, 0xF8, 0x13, 0x56}, 0},
    {0x65, 6, {0x78, 0x1A, 0x70, 0x0B, 0x56, 0x13}, 0},
    {0x66, 6, {0x38, 0x24, 0x72, 0xFC, 0x13, 0x56}, 0},
    {0x68, 7, {0xB3, 0x08, 0x0E, 0x08, 0x0E, 0x0A, 0x0A}, 0},
    {0x69, 7, {0xB3, 0x08, 0x0E, 0x08, 0x0E, 0x0A, 0x0A}, 0},
    {0x6A, 2, {0x00, 0x00}, 0},
    {0x3A, 1, {0x05}, 0},
    {0x36, 1, {0x08}, 0},
    {0x7C, 2, {0xB6, 0x29}, 0},
    {0xAC, 1, {0x40}, 0},
    {0xC3, 1, {0x1A}, 0},
    {0xC4, 1, {0x24}, 0},
    {0xC9, 1, {0x2F}, 0},
    {0xF0, 6, {0x11, 0x17, 0x08, 0x06, 0x05, 0x38}, 0},
    {0xF1, 6, {0x4D, 0x72, 0x72, 0x2D, 0x34, 0x8F}, 0},
    {0xF2, 6, {0x11, 0x17, 0x08, 0x06, 0x05, 0x38}, 0},
    {0xF3, 6, {0x4D, 0x72, 0x72, 0x2D, 0x34, 0x8F}, 0},
    {0xB4, 1, {0x0A}, 0},
    // {0x35, 1, {0x00}, 0},
    {0xFE, 0, {}, 0},
    {0xEE, 0, {}, 0},
    {0x11, 0, {}, 120}, /* Sleep Out */
    {0x29, 0, {}, 20},   /* Display On */
};

static int gc9b72_transmit_cmd(uint8_t cmd, const uint8_t *data, size_t len)
{
    uint8_t aligned_data[sizeof(init_sequence[0].data)] __aligned(4);

    if (len > sizeof(aligned_data)) {
        return -EINVAL;
    }

    if (len > 0) {
        memcpy(aligned_data, data, len);
    }

    /* Single-line register frame: 02 00 CMD 00, followed by parameters. */
    struct mspi_xfer_packet pkt = {
        .dir      = MSPI_TX,
        .cmd      = 0x02,
        .address  = (uint32_t)cmd << 8,
        .data_buf = len > 0 ? aligned_data : NULL,
        .num_bytes = len,
    };
    struct mspi_xfer xfer = {
        .async      = false,
        .xfer_mode  = MSPI_PIO,
        .tx_dummy   = 0,
        .cmd_length = 1,
        .addr_length = 3,
        .hold_ce    = false,
        .priority   = 1,
        .packets    = &pkt,
        .num_packet = 1,
        .timeout    = GC9B72_XFER_TIMEOUT_MS,
    };
    return mspi_transceive(mspi_dev, &gc9b72_dev_id, &xfer);
}

static int gc9b72_write_cmd(uint8_t cmd, uint8_t data)
{
    return gc9b72_transmit_cmd(cmd, &data, sizeof(data));
}

static int gc9b72_set_io_mode(enum mspi_io_mode mode)
{
    struct mspi_dev_cfg cfg = {
        .io_mode = mode,
        .freq = mode == MSPI_IO_MODE_QUAD_1_1_4 ?
                    GC9B72_MSPI_FREQ_HZ : GC9B72_COMMAND_FREQ_HZ,
    };
    return mspi_dev_config(mspi_dev, &gc9b72_dev_id,
                           MSPI_DEVICE_CONFIG_IO_MODE | MSPI_DEVICE_CONFIG_FREQUENCY, &cfg);
}

/* RAMWR header and pixels must share one CS assertion: 32 00 2C 00 ... */
static int gc9b72_transmit_pixels(const uint8_t *data, size_t len)
{
    struct mspi_xfer_packet packet = {
        .dir       = MSPI_TX,
        .cmd       = 0x32,
        .address   = 0x002C00,
        .data_buf  = (uint8_t *)data,
        .num_bytes = len,
    };
    struct mspi_xfer xfer = {
        .async       = false,
        .xfer_mode   = MSPI_PIO,
        .tx_dummy    = 0,
        .cmd_length  = 1,
        .addr_length = 3,
        .hold_ce     = false,
        .priority    = 1,
        .packets     = &packet,
        .num_packet  = 1,
        .timeout     = GC9B72_XFER_TIMEOUT_MS,
    };
    return mspi_transceive(mspi_dev, &gc9b72_dev_id, &xfer);
}

/* Set display window (CASET + RASET) */
static int gc9b72_set_window(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    uint8_t caset[4] = {x1 >> 8, x1 & 0xFF, x2 >> 8, x2 & 0xFF};
    uint8_t raset[4] = {y1 >> 8, y1 & 0xFF, y2 >> 8, y2 & 0xFF};
    int ret = gc9b72_set_io_mode(MSPI_IO_MODE_SINGLE);
    if (ret < 0) {
        return ret;
    }

    ret = gc9b72_transmit_cmd(0x2A, caset, sizeof(caset));
    if (ret < 0) {
        return ret;
    }

    return gc9b72_transmit_cmd(0x2B, raset, sizeof(raset));
}

/* Shared by contiguous and strided writes. Single-threaded use. */
int gc9b72_write_area_strided(const struct gc9b72_area *area,
                              const uint16_t *colors, uint16_t stride_pixels,
                              uint16_t solid_rgb565, bool swap_bytes)
{
    if (area == NULL) {
        return -EINVAL;
    }
    int32_t width = (int32_t)area->x2 - area->x1 + 1;
    int32_t height = (int32_t)area->y2 - area->y1 + 1;
    int ret = 0;

    if (width <= 0 || height <= 0 || area->x1 < 0 || area->y1 < 0 ||
        area->x2 >= DISP_HOR_RES || area->y2 >= DISP_VER_RES ||
        (colors != NULL && stride_pixels < width)) {
        return -EINVAL;
    }

    /* api_transceive() gets/puts runtime PM for every packet. Keep one outer
     * reference so CASET/RASET/RAMWR do not suspend/resume the FLPR pins. */
    ret = pm_device_runtime_get(mspi_dev);
    if (ret < 0) {
        return ret;
    }

    for (int32_t line = 0; line < height; ) {
        uint16_t lines = MIN(GC9B72_FLUSH_CHUNK_LINES, height - line);
        size_t pixels = (size_t)width * lines;
        uint16_t y1 = area->y1 + line;

        for (uint16_t row = 0; row < lines; ++row) {
            const uint16_t *source = colors != NULL
                                         ? colors + ((size_t)line + row) * stride_pixels
                                         : NULL;
            for (int32_t col = 0; col < width; ++col) {
                size_t i = (size_t)row * width + col;
                uint16_t rgb565 = solid_rgb565;
                if (source != NULL) {
                    rgb565 = source[col];
                    if (swap_bytes) {
                        rgb565 = (uint16_t)((rgb565 >> 8) | (rgb565 << 8));
                    }
                }
                /* MSPI endian config does not swap the two bytes of RGB565. */
                pixel_buf[2 * i] = rgb565 >> 8;
                pixel_buf[2 * i + 1] = rgb565 & 0xFF;
            }
        }

        ret = gc9b72_set_window(area->x1, y1, area->x2, y1 + lines - 1);
        if (ret == 0) {
            ret = gc9b72_set_io_mode(MSPI_IO_MODE_QUAD_1_1_4);
        }
        if (ret == 0) {
            ret = gc9b72_transmit_pixels(pixel_buf, pixels * 2U);
        }
        if (ret < 0) {
            LOG_ERR("Display pixel chunk failed at y=%u (%d)", y1, ret);
            break;
        }
        line += lines;
    }

    int restore_ret = gc9b72_set_io_mode(MSPI_IO_MODE_SINGLE);
    if (restore_ret < 0) {
        LOG_ERR("Restore single-line mode failed: %d", restore_ret);
    }
    int pm_ret = pm_device_runtime_put(mspi_dev);
    if (pm_ret < 0) {
        LOG_ERR("Release display runtime PM failed: %d", pm_ret);
    }
    return ret < 0 ? ret : restore_ret < 0 ? restore_ret : pm_ret;
}

int gc9b72_write_area(const struct gc9b72_area *area,
                       const uint16_t *colors, uint16_t solid_rgb565, bool swap_bytes)
{
    uint16_t stride = area != NULL ? (int32_t)area->x2 - area->x1 + 1 : 0;
    return gc9b72_write_area_strided(area, colors, stride, solid_rgb565, swap_bytes);
}

int gc9b72_fill(uint16_t rgb565)
{
    const struct gc9b72_area area = {0, 0, DISP_HOR_RES - 1, DISP_VER_RES - 1};
    return gc9b72_write_area(&area, NULL, rgb565, false);
}

/* Run the init register sequence */
static int gc9b72_send_init_sequence(void)
{
    for (size_t i = 0; i < ARRAY_SIZE(init_sequence); i++) {
        int ret;

        if (init_sequence[i].data_len == 1) {
            ret = gc9b72_write_cmd(init_sequence[i].cmd,
                                   init_sequence[i].data[0]);
        } else {
            ret = gc9b72_transmit_cmd(init_sequence[i].cmd,
                                      init_sequence[i].data,
                                      init_sequence[i].data_len);
        }
        if (ret < 0) {
            LOG_ERR("LCD init command 0x%02x failed: %d",
                    init_sequence[i].cmd, ret);
            return ret;
        }

        if (init_sequence[i].delay_ms > 0) {
            k_msleep(init_sequence[i].delay_ms);
        }
    }

    return 0;
}

int gc9b72_init(void)
{
    LOG_INF("GC9B72 init start");
#if GC9B72_MSPI_FREQ_HZ == 64000000U
    gc9b72_high_speed_enabled = false;
#endif

    /* Verify MSPI/FLPR ready before touching Port 2 GPIO */
    if (!device_is_ready(mspi_dev)) {
        LOG_ERR("sQSPI device not ready");
        return -ENODEV;
    }
    LOG_INF("sQSPI device ready");

    /* Hardware reset — P2.7 is active low and starts released high. */
    int ret = gpio_pin_configure_dt(&lcd_rst, GPIO_OUTPUT_INACTIVE);
    if (ret < 0) {
        LOG_ERR("LCD reset release failed: %d", ret);
        return ret;
    }

    k_msleep(10);

    ret = gpio_pin_set_dt(&lcd_rst, 1);
    if (ret < 0) {
        LOG_ERR("LCD reset assert failed: %d", ret);
        return ret;
    }
    k_msleep(100);

    ret = gpio_pin_set_dt(&lcd_rst, 0);
    if (ret < 0) {
        LOG_ERR("LCD reset release failed: %d", ret);
        return ret;
    }
    k_msleep(120);
    LOG_INF("Hardware reset done");

    /* Register device with sQSPI controller */
    struct mspi_dev_cfg dev_cfg = {
        .freq = GC9B72_COMMAND_FREQ_HZ,
        .io_mode = MSPI_IO_MODE_SINGLE,
        .data_rate = MSPI_DATA_RATE_SINGLE,
        .cpp = MSPI_CPP_MODE_0,
        .endian = MSPI_XFER_BIG_ENDIAN,
        .ce_polarity = MSPI_CE_ACTIVE_LOW,
    };
    ret = mspi_dev_config(mspi_dev, &gc9b72_dev_id,
                              MSPI_DEVICE_CONFIG_ALL, &dev_cfg);
    if (ret < 0) {
        LOG_ERR("mspi_dev_config failed: %d", ret);
        return ret;
    }
    LOG_INF("mspi_dev_config OK");
#if GC9B72_MSPI_FREQ_HZ == 64000000U
    /* Select the high-speed path only after successful bus initialization. */
    gc9b72_apply_high_speed_pads();
    gc9b72_high_speed_enabled = true;
    LOG_INF("sQSPI 64 MHz enabled: sample_delay=0 BIAS=0x%x",
            (unsigned)NRF_GPIOHSPADCTRL->BIAS);
#endif
    LOG_INF("Bus clocks: commands=%u Hz, pixels=%u Hz",
            GC9B72_COMMAND_FREQ_HZ, GC9B72_MSPI_FREQ_HZ);

    /* Send init register sequence */
    ret = gc9b72_send_init_sequence();
    if (ret < 0) {
        return ret;
    }
    LOG_INF("GC9B72 init sequence sent (%d cmds)", (int)ARRAY_SIZE(init_sequence));

    /* Enable backlight via PWM after all Port 2 GPIO operations. */
    if (device_is_ready(backlight_dev)) {
        ret = pwm_set(backlight_dev, 0, PWM_USEC(1000), PWM_USEC(950), 0);
        if (ret < 0) {
            LOG_ERR("Backlight enable failed: %d", ret);
            return ret;
        }
        LOG_INF("Backlight on (95%%)");
        current_brightness = 95;
    } else {
        LOG_WRN("PWM device not ready, backlight skipped");
    }

    LOG_INF("GC9B72 init complete");
    return 0;
}

int gc9b72_set_brightness(uint8_t percent)
{
    if (!device_is_ready(backlight_dev)) {
        return -ENODEV;
    }
    if (percent > 100) {
        percent = 100;
    }
    uint32_t pulse = PWM_USEC(1000) * percent / 100;
    int ret = pwm_set(backlight_dev, 0, PWM_USEC(1000), pulse, 0);
    if (ret < 0) {
        LOG_ERR("Set backlight brightness failed: %d", ret);
        return ret;
    }
    current_brightness = percent;
    return 0;
}

uint8_t gc9b72_get_brightness(void)
{
    return current_brightness;
}

uint32_t gc9b72_get_configured_frequency(void)
{
    return GC9B72_MSPI_FREQ_HZ;
}
