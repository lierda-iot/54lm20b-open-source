/*
 * SPDX-FileCopyrightText: Copyright (c) 2024 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "drivers/uwb/hsspi.h"

#define DT_DRV_COMPAT qorvo_hsspi

#include <drivers/uwb/hsspi_helpers.h>
#include <stdint.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/pm/device_runtime.h>
#include <zephyr/pm/device.h>
LOG_MODULE_REGISTER(hsspi, CONFIG_HSSPI_LOG_LEVEL);

// HOST
#define STC_WR (1 << 7)
#define STC_PRD (1 << 6)
#define STC_RD (1 << 5)

// SOC
#define STC_ODW (1 << 7) // Output Data Waiting. SoC -> Host data available.
#define STC_OA (1 << 6) // Output active. SoC -> Host transaction in progress.
#define STC_READY (1 << 5) // SoC Ready to for SPI transaction.
#define STC_ERR (1 << 4)

typedef struct stc_header_s {
	uint8_t flag;
	uint8_t ul;
	uint16_t length;
} STC_HEADER;

void hsspi_cs_gpio_set(const struct device *dev, bool val)
{
	const struct hsspi_driver_config *config = dev->config;
	const struct gpio_dt_spec *cs = &((config->bus).config.cs.gpio);
	gpio_pin_set_dt(cs, val);
}

void hsspi_reset_gpio_set(const struct device *dev, bool val)
{
	const struct hsspi_driver_config *config = dev->config;
	gpio_pin_set_dt(&config->reset, val);
}

void hsspi_reset(const struct device *dev, bool bootrom)
{
	if (bootrom) {
		hsspi_cs_gpio_set(dev, 1);
	}
	hsspi_reset_gpio_set(dev, 1);
	k_msleep(5);
	hsspi_reset_gpio_set(dev, 0);
	if (bootrom) {
		k_usleep(100);
		hsspi_cs_gpio_set(dev, 0);
	}
}

/* Awake chip by lowering the CS pin for 500 us then waiting for 3.5 ms. */
static int awake_chip(const struct device *dev)
{
	hsspi_cs_gpio_set(dev, true);
	k_usleep(WAKEUP_DURATION_US);
	hsspi_cs_gpio_set(dev, false);
	return 0;
}

static inline int bus_get(const struct device *dev)
{
	int ret = pm_device_runtime_get(dev);
	if (ret < 0)
		LOG_ERR("Could not PM resume on %s: %d", dev->name, ret);
	return ret;
}

static inline int bus_put_return(const struct device *dev, int result)
{
	int ret = pm_device_runtime_put(dev);
	if (ret < 0)
		LOG_ERR("Could not PM suspend on %s: %d", dev->name, ret);
	return ret ? ret : result;
}

int hsspi_preread(const struct device *dev)
{
	const struct hsspi_driver_config *config = dev->config;
	STC_HEADER stc_header_host, stc_header_soc;
	int ret;

	/* Check if there is something to read */
	if (gpio_pin_get_dt(&config->ss_irq) == 0) {
		return -EWOULDBLOCK;
	}

	struct spi_buf wr_prd[1] = {
	    {.buf = &stc_header_host, .len = sizeof(stc_header_host)}};
	struct spi_buf_set to_wr = {.buffers = wr_prd, .count = 1};
	struct spi_buf rd_prd[1] = {
	    {.buf = &stc_header_soc, .len = sizeof(stc_header_soc)}};
	struct spi_buf_set to_rd = {.buffers = rd_prd, .count = 1};

	/* Perform pre-read. */
	stc_header_host.flag = STC_PRD;
	stc_header_host.ul = 0;
	stc_header_host.length = 0;

	/* PM resume the SPI controller. */
	ret = bus_get(config->bus.bus);
	if (ret < 0)
		return ret;

	ret = spi_transceive_dt(&config->bus, &to_wr, &to_rd);
	if (ret < 0) {
		LOG_ERR("Unable to issue PRD transaction (%d)", ret);
		goto dev_put;
	}
	if (!(stc_header_soc.flag & STC_ODW)) {
		/* SOC was not ready to send data! Retry! */
		ret = -EAGAIN;
	} else {
		ret = stc_header_soc.length;
	}

dev_put:
	/* PM suspend the SPI controller. */
	return bus_put_return(config->bus.bus, ret);
}

int hsspi_read(const struct device *dev, enum qm3x_transport_msg_type *ul,
	       uint8_t *rx_buffer, uint16_t len)
{
	const struct hsspi_driver_config *config = dev->config;
	STC_HEADER stc_header_host, stc_header_soc;
	int ret;

	struct spi_buf wr_packets[2] = {{.buf = &stc_header_host,
					 .len = sizeof(stc_header_host)},
					{.buf = NULL, .len = len}};
	struct spi_buf_set to_wr = {.buffers = wr_packets, .count = 2};
	struct spi_buf rd_packets[2] = {{.buf = &stc_header_soc,
					 .len = sizeof(stc_header_soc)},
					{.buf = rx_buffer, .len = len}};
	struct spi_buf_set to_rd = {.buffers = rd_packets, .count = 2};

	/* Perform read. */
	stc_header_host.flag = STC_RD;
	stc_header_host.ul = 0;
	stc_header_host.length = 0;

	/* PM resume the SPI controller. */
	ret = bus_get(config->bus.bus);
	if (ret < 0)
		return ret;

	ret = spi_transceive_dt(&config->bus, &to_wr, &to_rd);
	if (ret < 0) {
		LOG_ERR("Unable to issue RD transaction (%d)", ret);
		goto dev_put;
	}
	*ul = stc_header_soc.ul;
	if (stc_header_soc.length != len) {
		/* PRD OK but length has changed for the RD!
		   Let caller retry itself with prd_done reset. */
		ret = -EPROTO;
	} else if (!(stc_header_soc.flag & STC_OA)) {
		/* PRD OK but bad SOC state during read!
		   Let caller retry itself without resetting prd_done so only
		   the RD is redo. */
		ret = -EAGAIN;
	}

dev_put:
	/* PM suspend the SPI controller. */
	return bus_put_return(config->bus.bus, ret);
}

int hsspi_write(const struct device *dev, enum qm3x_transport_msg_type ul,
		uint8_t *tx_buffer, uint16_t len)
{
	const struct hsspi_driver_config *config = dev->config;
	STC_HEADER stc_header_host, stc_header_soc;
	int ret;

	struct spi_buf wr_packets[2] = {{.buf = &stc_header_host,
					 .len = sizeof(stc_header_host)},
					{.buf = tx_buffer, .len = len}};
	struct spi_buf_set to_wr = {.buffers = wr_packets, .count = 2};
	struct spi_buf rd_packets[3] = {{.buf = &stc_header_soc,
					 .len = sizeof(stc_header_soc)},
					{.buf = NULL, .len = len}};
	struct spi_buf_set to_rd = {.buffers = rd_packets, .count = 2};

	stc_header_host.flag = STC_WR;
	stc_header_host.ul = ul;
	stc_header_host.length = len;

	/* PM resume the SPI controller. */
	ret = bus_get(config->bus.bus);
	if (ret < 0)
		return ret;

	ret = spi_transceive_dt(&config->bus, &to_wr, &to_rd);
	if (ret < 0) {
		LOG_ERR("Unable to issue WR transaction (%d)", ret);
		goto dev_put;
	}
	if (stc_header_soc.flag == 0x00 || stc_header_soc.flag == 0xff) {
		/* SOC may be in sleep mode. */
		awake_chip(dev);
		ret = -EBUSY;
	} else if (!(stc_header_soc.flag & STC_READY)) {
		/* SOC wasn't ready to receive! */
		ret = -EAGAIN;
	}

dev_put:
	/* PM suspend the SPI controller. */
	return bus_put_return(config->bus.bus, ret);
}

int hsspi_disable_irq(const struct device *dev)
{
	const struct hsspi_driver_config *config = dev->config;
	return gpio_pin_interrupt_configure_dt(&config->ss_irq,
					       GPIO_INT_DISABLE);
}

int hsspi_enable_irq(const struct device *dev)
{
	const struct hsspi_driver_config *config = dev->config;
	return gpio_pin_interrupt_configure_dt(&config->ss_irq,
					       GPIO_INT_LEVEL_ACTIVE);
}

void hsspi_setup_irq(const struct device *dev, hsspi_irq_callback_t cb,
		     void *user_data)
{
	struct hsspi_driver_data *data = dev->data;
	unsigned int key = irq_lock();
	data->irq_cb = cb;
	data->irq_cb_user_data = user_data;
	irq_unlock(key);
}

static void hsspi_isr(const struct device *dev, struct gpio_callback *cb,
		      uint32_t pins)
{
	struct hsspi_driver_data *data =
	    CONTAINER_OF(cb, struct hsspi_driver_data, ss_irq_cb_data);
	if (data->irq_cb) {
		hsspi_disable_irq(data->dev);
		data->irq_cb(dev, data->irq_cb_user_data);
	}
}

static int hsspi_init(const struct device *dev)
{
	const struct hsspi_driver_config *config = dev->config;
	struct hsspi_driver_data *data = dev->data;
	int ret;

	data->dev = dev;

	if (!device_is_ready(config->ss_irq.port)) {
		LOG_ERR("SS_IRQ GPIO not ready");
		return -ENODEV;
	}
	if (!device_is_ready(config->reset.port)) {
		LOG_ERR("RESET GPIO not ready");
		return -ENODEV;
	}
	if (!spi_is_ready_dt(&config->bus)) {
		LOG_ERR("SPI bus %s not ready", config->bus.bus->name);
		return -ENODEV;
	}

	ret = gpio_pin_configure_dt(&config->ss_irq, GPIO_INPUT);
	if (ret < 0) {
		LOG_ERR("Could not configure SS_IRQ GPIO (%d)", ret);
		return ret;
	}
	ret = gpio_pin_configure_dt(&config->reset, GPIO_OUTPUT | GPIO_PULL_UP);
	if (ret < 0) {
		LOG_ERR("Could not configure RESET GPIO (%d)", ret);
		return ret;
	}

	/* Check if the hardware power management is supported. */
	if (!device_is_ready(config->pm.port)) {
		LOG_INF(
		    "PM GPIO not ready or not provided in the device tree. Hard PM not supported");
		data->hard_pm_supported = false;
	} else {
		ret = gpio_pin_configure_dt(&config->pm, GPIO_OUTPUT);
		if (ret < 0) {
			LOG_WRN(
			    "Could not configure PM GPIO: %d. Hard PM not supported",
			    ret);
			data->hard_pm_supported = false;
		} else {
			LOG_INF(
			    "Hard PM supported on GPIO port %s, pin %d, with %d us regulator delay",
			    config->pm.port->name, config->pm.pin,
			    data->hard_pm_delay_us);
			data->hard_pm_supported = true;
		}
	}

	/* Setup IRQ callback. */
	gpio_init_callback(&data->ss_irq_cb_data, hsspi_isr,
			   BIT(config->ss_irq.pin));
	gpio_add_callback(config->ss_irq.port, &data->ss_irq_cb_data);
	/* Other fields initialisation. */
	k_mutex_init(&data->awake_mutex);
	k_condvar_init(&data->awake_condvar);
	atomic_set(&data->irq_count, 0);
	/* Assert RESET gpio. It will be deasserted by hsspi_helpers_init(). */
	hsspi_reset_gpio_set(dev, 1);
	hsspi_helpers_init(data);

#ifdef CONFIG_PM_DEVICE
	/* Enable runtime PM on the SPI controller. */
	ret = pm_device_runtime_enable(config->bus.bus);
	if (ret < 0) {
		LOG_ERR("Could not enable PM on %s: %d", config->bus.bus->name,
			ret);
		return ret;
	}
	/* Enable runtime PM on this device. */
	ret = pm_device_runtime_enable(dev);
	if (ret < 0) {
		LOG_ERR("Could not enable PM on %s: %d", dev->name, ret);
	}
	/* Start in PM_DEVICE_STATE_OFF or PM_DEVICE_STATE_SUSPENDED state. */
	if (pm_device_on_power_domain(dev)) {
		pm_device_init_off(dev);
	} else {
		pm_device_init_suspended(dev);
	}
#else
	atomic_set(&data->pm_usage, 1);
	ret = hsspi_pm_put_device(dev);
#endif /* CONFIG_PM_DEVICE */
	return ret;
}

static int hsspi_pm_hard_power_on(const struct device *dev)
{
	struct hsspi_driver_data *data = dev->data;
	const struct hsspi_driver_config *config = dev->config;
	int ret = 0;

	if (!data->hard_pm_supported) {
		return ret;
	}
	/* Reconfigure RESET GPIO and put the UWB chip in reset state. */
	ret = gpio_pin_configure_dt(&config->reset, GPIO_OUTPUT_INACTIVE);
	if (ret < 0) {
		LOG_ERR("%s: Could not configure RESET GPIO %d", __func__, ret);
		return ret;
	}
	/* Power on the UWB chip via regulator GPIO. */
	ret = gpio_pin_set_dt(&config->pm, 1);
	if (ret < 0) {
		LOG_ERR("%s: Could not set PM GPIO %d", __func__, ret);
		return ret;
	}
	k_busy_wait(data->hard_pm_delay_us);
	return ret;
}

static int hsspi_pm_hard_power_off(const struct device *dev)
{
	struct hsspi_driver_data *data = dev->data;
	const struct hsspi_driver_config *config = dev->config;

	int ret = 0;

	if (!data->hard_pm_supported) {
		return ret;
	}
	/* Power off the UWB chip via regulator GPIO. */
	ret = gpio_pin_set_dt(&config->pm, 0);
	if (ret < 0) {
		LOG_ERR("%s: Could not set PM GPIO %d", __func__, ret);
		return ret;
	}
	/* In this PM state, it's useless to set the UWB chip in reset state since it's not powered.
	 * So, disconnect RESET GPIO to consume less power to avoid current leakage. */
	ret = gpio_pin_configure_dt(&config->reset, GPIO_DISCONNECTED);
	if (ret < 0) {
		LOG_ERR("%s: Could not configure RESET GPIO %d", __func__, ret);
	}
	return ret;
}

static int hsspi_pm_soft_on(const struct device *dev)
{
	const struct hsspi_driver_config *config = dev->config;
	const struct gpio_dt_spec *cs = &((config->bus).config.cs.gpio);
	int ret;

	/* Reconfigure SS_IRQ and CS GPIOs. */
	ret = gpio_pin_configure_dt(&config->ss_irq, GPIO_INPUT);
	if (ret < 0) {
		LOG_ERR("%s: Could not configure SS_IRQ GPIO %d", __func__,
			ret);
		return ret;
	}
	ret = gpio_pin_configure_dt(cs, GPIO_OUTPUT_INACTIVE);
	if (ret < 0) {
		LOG_ERR("%s: Could not configure CS GPIO %d", __func__, ret);
		return ret;
	}
	/* Release the reset pin. */
	hsspi_reset_gpio_set(dev, 0);
	ret = hsspi_enable_irq(dev);
	if (ret < 0) {
		LOG_ERR("%s: Could not enable irq %d", __func__, ret);
	}
	return ret;
}

static int hsspi_pm_soft_off(const struct device *dev)
{
	const struct hsspi_driver_config *config = dev->config;
	const struct gpio_dt_spec *cs = &((config->bus).config.cs.gpio);
	int ret;

	ret = hsspi_disable_irq(dev);
	if (ret < 0) {
		LOG_ERR("%s: Could not disable irq %d", __func__, ret);
	}
	/* Set the UWB chip in reset state to consume less power. */
	hsspi_reset_gpio_set(dev, 1);
	/* Disconnect SS_IRQ and CS GPIOs to consume less power. */
	ret = gpio_pin_configure_dt(&config->ss_irq, GPIO_DISCONNECTED);
	if (ret < 0) {
		LOG_ERR("%s: Could not configure SS_IRQ GPIO %d", __func__,
			ret);
		return ret;
	}
	ret = gpio_pin_configure_dt(cs, GPIO_DISCONNECTED);
	if (ret < 0) {
		LOG_ERR("%s: Could not configure CS GPIO %d", __func__, ret);
	}
	return ret;
}

static int hsspi_pm_action(const struct device *dev,
			   enum pm_device_action action)
{
#ifndef CONFIG_PM_DEVICE
	struct hsspi_driver_data *data = dev->data;
#endif
	int ret;

	switch (action) {
	case PM_DEVICE_ACTION_TURN_ON:
	case PM_DEVICE_ACTION_RESUME:
#ifndef CONFIG_PM_DEVICE
		if (atomic_inc(&data->pm_usage) != 0)
			return 0;
#endif
		ret = hsspi_pm_hard_power_on(dev);
		if (ret < 0) {
			return ret;
		}
		ret = hsspi_pm_soft_on(dev);
		if (ret < 0) {
			return ret;
		}
		break;
	case PM_DEVICE_ACTION_TURN_OFF:
	case PM_DEVICE_ACTION_SUSPEND:
#ifndef CONFIG_PM_DEVICE
		if (atomic_dec(&data->pm_usage) != 1)
			return 0;
#endif
		ret = hsspi_pm_soft_off(dev);
		if (ret < 0) {
			return ret;
		}
		ret = hsspi_pm_hard_power_off(dev);
		if (ret < 0) {
			return ret;
		}
		break;
	default:
		return -ENOTSUP;
	}
	return 0;
}

int hsspi_pm_get_device(const struct device *dev)
{
#ifdef CONFIG_PM_DEVICE
	return pm_device_runtime_get(dev);
#else
	return hsspi_pm_action(dev, PM_DEVICE_ACTION_RESUME);
#endif
}

int hsspi_pm_put_device(const struct device *dev)
{
#ifdef CONFIG_PM_DEVICE
	return pm_device_runtime_put(dev);
#else
	return hsspi_pm_action(dev, PM_DEVICE_ACTION_SUSPEND);
#endif
}

#define HSSPI(i) DT_INST(i, qorvo_hsspi)

/* Get the pm-delay-us property of the current compatible qorvo,hsspi node
from the device tree or fallback to HARD_PM_DELAY_US. */
#define hsspi_INIT(i)                                                          \
	static struct hsspi_driver_data hsspi_data_##i = {                     \
	    .irq_cb = NULL,                                                    \
	    .hard_pm_delay_us =                                                \
		DT_PROP_OR(HSSPI(i), pm_delay_us, HARD_PM_DELAY_US),           \
	};                                                                     \
                                                                               \
	static const struct hsspi_driver_config hsspi_config_##i = {           \
	    .bus = SPI_DT_SPEC_INST_GET(                                       \
		i, SPI_OP_MODE_MASTER | SPI_TRANSFER_MSB | SPI_WORD_SET(8)),   \
	    .ss_irq = GPIO_DT_SPEC_INST_GET(i, ss_irq_gpios),                  \
	    .reset = GPIO_DT_SPEC_INST_GET(i, reset_gpios),                    \
	    .pm = GPIO_DT_SPEC_INST_GET_OR(i, pm_gpios, {0}),                  \
	};                                                                     \
                                                                               \
	PM_DEVICE_DT_INST_DEFINE(i, hsspi_pm_action);                          \
                                                                               \
	DEVICE_DT_INST_DEFINE(i, hsspi_init, PM_DEVICE_DT_INST_GET(i),         \
			      &hsspi_data_##i, &hsspi_config_##i, POST_KERNEL, \
			      90, NULL);

DT_INST_FOREACH_STATUS_OKAY(hsspi_INIT)
