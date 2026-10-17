#include "sqspi_test.h"

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/mspi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(sqspi_test, LOG_LEVEL_INF);

#define SQSPI_XFER_TIMEOUT_MS 1000U
#define SQSPI_PROBE_BYTES 32U

#ifndef CONFIG_APP_SQSPI_TEST_FREQ
#define CONFIG_APP_SQSPI_TEST_FREQ 16000000
#endif

static const struct device *const sqspi =
	DEVICE_DT_GET(DT_NODELABEL(sqspi));

static const struct mspi_dev_id sqspi_dev_id = {
	.dev_idx = 0,
};

#if DT_NODE_EXISTS(DT_ALIAS(lcd_rst))
static const struct gpio_dt_spec lcd_rst =
	GPIO_DT_SPEC_GET(DT_ALIAS(lcd_rst), gpios);
#endif

#if DT_NODE_EXISTS(DT_ALIAS(lcd_ldo_en1))
static const struct gpio_dt_spec lcd_ldo_en1 =
	GPIO_DT_SPEC_GET(DT_ALIAS(lcd_ldo_en1), gpios);
#endif

#if DT_NODE_EXISTS(DT_ALIAS(lcd_ldo_en2))
static const struct gpio_dt_spec lcd_ldo_en2 =
	GPIO_DT_SPEC_GET(DT_ALIAS(lcd_ldo_en2), gpios);
#endif

static int sqspi_configure(enum mspi_io_mode io_mode, uint32_t frequency)
{
	const struct mspi_dev_cfg cfg = {
		.freq = frequency,
		.io_mode = io_mode,
		.data_rate = MSPI_DATA_RATE_SINGLE,
		.cpp = MSPI_CPP_MODE_0,
		.endian = MSPI_XFER_BIG_ENDIAN,
		.ce_polarity = MSPI_CE_ACTIVE_LOW,
	};

	return mspi_dev_config(sqspi, &sqspi_dev_id,
			       MSPI_DEVICE_CONFIG_ALL, &cfg);
}

static int sqspi_transfer(enum mspi_xfer_direction direction,
			      uint32_t command, uint32_t address,
			      uint8_t *data, size_t length,
			      uint8_t command_length, uint8_t address_length,
			      uint16_t rx_dummy)
{
	const struct mspi_xfer_packet packet = {
		.dir = direction,
		.cmd = command,
		.address = address,
		.num_bytes = length,
		.data_buf = data,
	};
	const struct mspi_xfer transfer = {
		.async = false,
		.xfer_mode = MSPI_PIO,
		.tx_dummy = 0,
		.rx_dummy = rx_dummy,
		.cmd_length = command_length,
		.addr_length = address_length,
		.hold_ce = false,
		.priority = MSPI_XFER_PRIORITY_HIGH,
		.packets = &packet,
		.num_packet = 1,
		.timeout = SQSPI_XFER_TIMEOUT_MS,
	};

	return mspi_transceive(sqspi, &sqspi_dev_id, &transfer);
}

static int sqspi_power_and_reset_display(void)
{
	int ret;

#if DT_NODE_EXISTS(DT_ALIAS(lcd_ldo_en1)) && \
	DT_NODE_EXISTS(DT_ALIAS(lcd_ldo_en2))
	ret = gpio_pin_configure_dt(&lcd_ldo_en1, GPIO_OUTPUT_ACTIVE);
	if (ret < 0) {
		return ret;
	}

	ret = gpio_pin_configure_dt(&lcd_ldo_en2, GPIO_OUTPUT_ACTIVE);
	if (ret < 0) {
		return ret;
	}
	k_msleep(10);
#else
	LOG_WRN("LCD LDO aliases are not present; skipping LDO enable");
#endif

	/* Port 2 is owned by FLPR, so only touch LCD reset after sQSPI is ready. */
#if DT_NODE_EXISTS(DT_ALIAS(lcd_rst))
	ret = gpio_pin_configure_dt(&lcd_rst, GPIO_OUTPUT_ACTIVE);
	if (ret < 0) {
		return ret;
	}
	k_msleep(10);

	ret = gpio_pin_configure_dt(&lcd_rst, GPIO_OUTPUT_INACTIVE);
	if (ret < 0) {
		return ret;
	}
	k_msleep(120);
#else
	LOG_WRN("LCD reset alias is not present; skipping display reset");
#endif

	return 0;
}

static void log_bytes(const char *label, const uint8_t *data, size_t length)
{
	char line[3 * 8 + 1];
	size_t shown = MIN(length, 8U);

	for (size_t i = 0; i < shown; ++i) {
		snprintk(&line[3 * i], sizeof(line) - 3 * i,
			 "%02x%s", data[i], (i + 1U < shown) ? " " : "");
	}
	line[3 * shown] = '\0';
	LOG_INF("%s (%u bytes): %s%s", label, (unsigned int)length, line,
		(length > shown) ? " ..." : "");
}

int sqspi_test_run(void)
{
	static uint8_t probe_data[SQSPI_PROBE_BYTES] __aligned(4);
	static uint8_t pixel_format[4] __aligned(4) = { 0x55U, 0U, 0U, 0U };
	static uint8_t display_id[3] __aligned(4);
	bool id_read_completed = false;
	int ret;

	LOG_INF("========================================");
	LOG_INF("sQSPI smoke test start");

	if (!device_is_ready(sqspi)) {
		LOG_ERR("sQSPI device is not ready");
		return -ENODEV;
	}
	LOG_INF("sQSPI device is ready: %s", sqspi->name);

	// ret = sqspi_power_and_reset_display();
	// if (ret < 0) {
	// 	LOG_ERR("LCD power/reset failed: %d", ret);
	// 	return ret;
	// }

	for (size_t i = 0; i < ARRAY_SIZE(probe_data); ++i) {
		probe_data[i] = (uint8_t)(0xA0U + i);
	}

	ret = sqspi_configure(MSPI_IO_MODE_SINGLE,
			      CONFIG_APP_SQSPI_TEST_FREQ);
	if (ret < 0) {
		LOG_ERR("Single-line configuration failed: %d", ret);
		return ret;
	}
	LOG_INF("Single-line mode configured at %u Hz",
		(unsigned int)CONFIG_APP_SQSPI_TEST_FREQ);

	/* Command-only transfer verifies command, CS, and clock generation. */
	ret = sqspi_transfer(MSPI_TX, 0xFE, 0, NULL, 0, 1, 0, 0);
	if (ret < 0) {
		LOG_ERR("Single-line command transfer failed: %d", ret);
		return ret;
	}
	LOG_INF("PASS: single-line command transfer");

	/* 0x3A=0x55 selects the GC9B72's normal RGB565 pixel format. */
	ret = sqspi_transfer(MSPI_TX, 0x3A, 0, pixel_format,
			     1, 1, 0, 0);
	if (ret < 0) {
		LOG_ERR("Single-line register transfer failed: %d", ret);
		return ret;
	}
	LOG_INF("PASS: single-line register transfer");

	/* 0x04 is the standard display identification read command. */
	memset(display_id, 0, sizeof(display_id));
	ret = sqspi_transfer(MSPI_RX, 0x04, 0, display_id,
			     sizeof(display_id), 1, 0, 0);
	if (ret < 0) {
		LOG_WRN("Display ID read did not complete: %d", ret);
	} else {
		id_read_completed = true;
		log_bytes("Display ID", display_id, sizeof(display_id));
		if ((display_id[0] == 0x00U && display_id[1] == 0x00U &&
		     display_id[2] == 0x00U) ||
		    (display_id[0] == 0xFFU && display_id[1] == 0xFFU &&
		     display_id[2] == 0xFFU)) {
			LOG_WRN("Display ID is all 0x00/0xFF; check LCD power and wiring");
		} else {
			LOG_INF("PASS: display returned a non-floating ID");
		}
	}

	ret = sqspi_configure(MSPI_IO_MODE_QUAD_1_1_4,
			      CONFIG_APP_SQSPI_TEST_FREQ);
	if (ret < 0) {
		LOG_ERR("Quad 1-1-4 configuration failed: %d", ret);
		return ret;
	}

	/* GC9B72 pixel writes use command 0x32 + 24-bit address + Quad data. */
	ret = sqspi_transfer(MSPI_TX, 0x32, 0x002C00, probe_data,
			     sizeof(probe_data), 1, 3, 0);
	if (ret < 0) {
		LOG_ERR("Quad 1-1-4 payload transfer failed: %d", ret);
		return ret;
	}
	LOG_INF("PASS: Quad 1-1-4 payload transfer");

	/* Leave the controller in the same mode used by command transfers. */
	ret = sqspi_configure(MSPI_IO_MODE_SINGLE,
			      CONFIG_APP_SQSPI_TEST_FREQ);
	if (ret < 0) {
		LOG_ERR("Restoring single-line mode failed: %d", ret);
		return ret;
	}

	if (id_read_completed) {
		LOG_INF("sQSPI smoke test PASS");
	} else {
		LOG_INF("sQSPI TX/Quad smoke test PASS; RX ID read needs review");
	}
	LOG_INF("A successful return code confirms controller/FLPR transfer completion;");
	LOG_INF("use a logic analyzer to verify SCK, CS, and DQ0..DQ3 waveforms.");
	LOG_INF("========================================");

	return 0;
}
