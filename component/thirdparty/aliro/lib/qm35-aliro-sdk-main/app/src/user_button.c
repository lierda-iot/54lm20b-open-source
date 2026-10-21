/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "user_button.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/shell/shell_uart.h>
#include <twr_app.h>

#define USER_BUTTON_DELAY_MS (1000)
#define DEBOUNCE_INTERVAL_MS (150)

LOG_MODULE_REGISTER(button, CONFIG_APP_LOG_LEVEL);

struct user_button_data {
	struct gpio_callback cb_data;
	struct k_timer timer;
	struct k_work work;
	int64_t last_push_time_ms;
	int push_count;
	user_button_clic_t app_cb;
};

static struct user_button_data g_user_button_data;
#ifndef CONFIG_BOARD_QPG6200DK
static const struct gpio_dt_spec user_led =
    GPIO_DT_SPEC_GET(DT_ALIAS(user_led), gpios);
#endif
static const struct gpio_dt_spec user_button =
    GPIO_DT_SPEC_GET(DT_ALIAS(user_button), gpios);

static void user_button_pushed(const struct device *dev,
			       struct gpio_callback *cb, uint32_t pins)
{
	int64_t push_time_ms = k_uptime_get();

	/* Debouncing the button. */
	if (g_user_button_data.push_count &&
	    ((push_time_ms - g_user_button_data.last_push_time_ms) <
	     DEBOUNCE_INTERVAL_MS)) {
		return;
	}
	if (g_user_button_data.push_count == 0) {
		/* Start the timer at the first push. */
		k_timer_start(&g_user_button_data.timer,
			      K_MSEC(USER_BUTTON_DELAY_MS), K_NO_WAIT);
	}
	g_user_button_data.push_count++;
	g_user_button_data.last_push_time_ms = push_time_ms;
}

static void led_blink(int count)
{
#ifndef CONFIG_BOARD_QPG6200DK
	int i;

	for (i = 0; i < count; i++) {
		gpio_pin_set_dt(&user_led, 1);
		k_msleep(100);
		gpio_pin_set_dt(&user_led, 0);
		k_msleep(100);
	}
#endif
}

static void user_button_timer_work(struct k_work *work)
{
	if (g_user_button_data.push_count >= 1 ||
	    g_user_button_data.push_count <= 2) {
		led_blink(g_user_button_data.push_count);
		g_user_button_data.app_cb(g_user_button_data.push_count);
		return;
	}
	LOG_WRN("Bad button push count: %d, no action done.",
		g_user_button_data.push_count);
	/* Re-init the button app trigger. */
	g_user_button_data.push_count = 0;
	g_user_button_data.last_push_time_ms = 0;
	gpio_pin_interrupt_configure_dt(&user_button, GPIO_INT_EDGE_TO_ACTIVE);
}

static void user_button_timer_expire(struct k_timer *timer)
{
	gpio_pin_interrupt_configure_dt(&user_button, GPIO_INT_DISABLE);
	k_work_submit(&g_user_button_data.work);
}

int user_button_init(user_button_clic_t callback)
{
	int ret;

	g_user_button_data.app_cb = callback;
	k_timer_init(&g_user_button_data.timer, user_button_timer_expire, NULL);
	k_work_init(&g_user_button_data.work, user_button_timer_work);

#ifndef CONFIG_BOARD_QPG6200DK
	if (!gpio_is_ready_dt(&user_led)) {
		LOG_ERR("The user led gpio is not ready");
		return -EIO;
	}
	ret = gpio_pin_configure_dt(&user_led, GPIO_OUTPUT_INACTIVE);
	if (ret != 0) {
		LOG_ERR("Error in the user led gpio configuration, %d", ret);
		return ret;
	}
#endif

	if (!gpio_is_ready_dt(&user_button)) {
		LOG_ERR("The user button gpio is not ready");
		return -EIO;
	}
	ret = gpio_pin_configure_dt(&user_button, GPIO_INPUT | GPIO_PULL_UP);
	if (ret != 0) {
		LOG_ERR("Error in the user button gpio configuration, %d", ret);
		return ret;
	}
	ret = gpio_pin_interrupt_configure_dt(&user_button,
					      GPIO_INT_EDGE_TO_ACTIVE);
	if (ret != 0) {
		LOG_ERR(
		    "Error %d: failed to configure interrupt on %s pin %d\n",
		    ret, user_button.port->name, user_button.pin);
		return ret;
	}
	gpio_init_callback(&g_user_button_data.cb_data, user_button_pushed,
			   BIT(user_button.pin));
	gpio_add_callback(user_button.port, &g_user_button_data.cb_data);
	return 0;
}
