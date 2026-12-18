#include "session.h"
/* AT/PPP流程沿用用户指定project-2。 */
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/logging/log_core.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/net/conn_mgr_monitor.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_ip.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/ppp.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/ring_buffer.h>
#include <zephyr/sys/util.h>

#include "modem.h"
#if !defined(CONFIG_BADGE_REFERENCE_DK)
#include "badge_power.h"
#define MODEM_SHUTDOWN_MS 65000
static bool s_ppp_started;
static bool s_data_mode;
#endif
static int s_close_error;
LOG_MODULE_REGISTER(badge_ppp, LOG_LEVEL_INF);
#define CAT1_UART_NODE DT_CHOSEN(zephyr_ppp_uart)
#define CAT1_UART_RUNTIME_BAUDRATE CONFIG_BADGE_MODEM_BAUDRATE
#define MODEM_AT_TIMEOUT_MS 2000
#define MODEM_DIAL_TIMEOUT_MS 10000
#define PPP_CONNECT_TIMEOUT_MS 120000
#define MODEM_ESCAPE_GUARD_MS 1100
#define MODEM_PRE_RESET_DELAY_MS 200
#define MODEM_POST_RESET_WAIT_MS 2000
#define MODEM_UART_SETTLE_MS 200
#define NETWORK_LED_BLINK_INTERVAL_MS 100
#define MODEM_RDY_TIMEOUT_MS 1500
#define MODEM_RX_BUF_SIZE 512U
#define MODEM_RX_RING_SIZE 4096U
#define MODEM_RX_ENABLE_TIMEOUT_US 50000

#define APP_EVT_PPP_CARRIER_ON BIT(0)
#define APP_EVT_PPP_CARRIER_OFF BIT(1)
#define APP_EVT_PPP_PHASE_RUNNING BIT(2)
#define APP_EVT_PPP_PHASE_DEAD BIT(3)
#define APP_EVT_L4_CONNECTED BIT(4)
#define APP_EVT_L4_DISCONNECTED BIT(5)
#define APP_EVT_IF_UP BIT(6)
#define APP_EVT_IF_DOWN BIT(7)

#define PPP_EVENT_MASK \
	(NET_EVENT_PPP_CARRIER_ON | NET_EVENT_PPP_CARRIER_OFF | \
	 NET_EVENT_PPP_PHASE_RUNNING | NET_EVENT_PPP_PHASE_DEAD)

#define L4_EVENT_MASK \
	(NET_EVENT_L4_CONNECTED | NET_EVENT_L4_DISCONNECTED)

#define IF_EVENT_MASK \
	(NET_EVENT_IF_UP | NET_EVENT_IF_DOWN)

static const struct device *const s_cat1_uart = DEVICE_DT_GET(CAT1_UART_NODE);
static struct net_if *s_ppp_iface;
static uint8_t s_modem_rx_buf_a[MODEM_RX_BUF_SIZE];
static uint8_t s_modem_rx_buf_b[MODEM_RX_BUF_SIZE];
static bool s_modem_use_buf_b, s_modem_rx_active, s_modem_rx_overflow;
RING_BUF_DECLARE(s_modem_rx_ring, MODEM_RX_RING_SIZE);
K_EVENT_DEFINE(s_app_events);
K_SEM_DEFINE(s_modem_rx_sem, 0, 1);
K_SEM_DEFINE(s_modem_rx_disabled_sem, 0, 1);
static void reduce_ppp_log_verbosity_after_linkup(void)
{
	int source_id;

	source_id = log_source_id_get("net_ppp");
	if (source_id >= 0) {
		(void)log_filter_set(NULL, Z_LOG_LOCAL_DOMAIN_ID, source_id, LOG_LEVEL_WRN);
	}

	source_id = log_source_id_get("net_l2_ppp");
	if (source_id >= 0) {
		(void)log_filter_set(NULL, Z_LOG_LOCAL_DOMAIN_ID, source_id, LOG_LEVEL_WRN);
	}
}

static struct net_if *get_ppp_iface(void)
{
	return net_if_get_first_by_type(&NET_L2_GET_NAME(PPP));
}

static void ppp_event_handler(uint64_t event, struct net_if *iface, void *info,
			      size_t info_length, void *user_data)
{
	ARG_UNUSED(info);
	ARG_UNUSED(info_length);
	ARG_UNUSED(user_data);

	if (iface != s_ppp_iface) {
		return;
	}

	switch (event) {
	case NET_EVENT_PPP_CARRIER_ON:
		LOG_INF("PPP carrier on");
		k_event_post(&s_app_events, APP_EVT_PPP_CARRIER_ON);
		break;
	case NET_EVENT_PPP_CARRIER_OFF:
		LOG_WRN("PPP carrier off");
		k_event_post(&s_app_events, APP_EVT_PPP_CARRIER_OFF);
		break;
	case NET_EVENT_PPP_PHASE_RUNNING:
		LOG_INF("PPP phase running");
		k_event_post(&s_app_events, APP_EVT_PPP_PHASE_RUNNING);
		break;
	case NET_EVENT_PPP_PHASE_DEAD:
		LOG_WRN("PPP phase dead");
		k_event_post(&s_app_events, APP_EVT_PPP_PHASE_DEAD);
		break;
	default:
		break;
	}
}

static void l4_event_handler(uint64_t event, struct net_if *iface, void *info,
			     size_t info_length, void *user_data)
{
	ARG_UNUSED(info);
	ARG_UNUSED(info_length);
	ARG_UNUSED(user_data);

	if (iface != s_ppp_iface) {
		return;
	}

	switch (event) {
	case NET_EVENT_L4_CONNECTED:
		LOG_INF("L4 connected");
		k_event_post(&s_app_events, APP_EVT_L4_CONNECTED);
		break;
	case NET_EVENT_L4_DISCONNECTED:
		LOG_WRN("L4 disconnected");
		k_event_post(&s_app_events, APP_EVT_L4_DISCONNECTED);
		break;
	default:
		break;
	}
}

static void iface_event_handler(uint64_t event, struct net_if *iface, void *info,
				size_t info_length, void *user_data)
{
	ARG_UNUSED(info);
	ARG_UNUSED(info_length);
	ARG_UNUSED(user_data);

	if (iface != s_ppp_iface) {
		return;
	}

	switch (event) {
	case NET_EVENT_IF_UP:
		LOG_INF("PPP net_if is up");
		k_event_post(&s_app_events, APP_EVT_IF_UP);
		break;
	case NET_EVENT_IF_DOWN:
		LOG_WRN("PPP net_if is down");
		k_event_post(&s_app_events, APP_EVT_IF_DOWN);
		break;
	default:
		break;
	}
}

NET_MGMT_REGISTER_EVENT_HANDLER(app_ppp_events, PPP_EVENT_MASK, ppp_event_handler, NULL);
NET_MGMT_REGISTER_EVENT_HANDLER(app_l4_events, L4_EVENT_MASK, l4_event_handler, NULL);
NET_MGMT_REGISTER_EVENT_HANDLER(app_if_events, IF_EVENT_MASK, iface_event_handler, NULL);

static void modem_uart_clear_rx_signal(void)
{
	while (k_sem_take(&s_modem_rx_sem, K_NO_WAIT) == 0) {
	}
}

static void modem_uart_clear_rx_disabled_signal(void)
{
	while (k_sem_take(&s_modem_rx_disabled_sem, K_NO_WAIT) == 0) {
	}
}

static int modem_uart_restart_async_rx(void)
{
	int err;

	s_modem_use_buf_b = true;
	err = uart_rx_enable(s_cat1_uart, s_modem_rx_buf_a, sizeof(s_modem_rx_buf_a),
			     MODEM_RX_ENABLE_TIMEOUT_US);
	if (err < 0) {
		LOG_ERR("Failed to enable CAT1 UART RX: %d", err);
		return err;
	}

	return 0;
}

static void modem_uart_callback(const struct device *dev, struct uart_event *evt, void *user_data)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(user_data);

	switch (evt->type) {
	case UART_RX_RDY: {
		uint8_t *data = evt->data.rx.buf + evt->data.rx.offset;
		uint32_t len = evt->data.rx.len;
		uint32_t written = ring_buf_put(&s_modem_rx_ring, data, len);

		if (written != len) {
			s_modem_rx_overflow = true;
		}

		(void)k_sem_give(&s_modem_rx_sem);
		break;
	}

	case UART_RX_BUF_REQUEST: {
		uint8_t *next_buf = s_modem_use_buf_b ? s_modem_rx_buf_a : s_modem_rx_buf_b;

		s_modem_use_buf_b = !s_modem_use_buf_b;
		(void)uart_rx_buf_rsp(s_cat1_uart, next_buf, sizeof(s_modem_rx_buf_a));
		break;
	}

	case UART_RX_STOPPED:
		LOG_WRN("CAT1 UART RX stopped, reason=%d", evt->data.rx_stop.reason);
		break;

	case UART_RX_DISABLED:
		(void)k_sem_give(&s_modem_rx_disabled_sem);
		if (s_modem_rx_active) {
			LOG_WRN("CAT1 UART RX disabled, restarting");
			(void)modem_uart_restart_async_rx();
		}
		break;

	default:
		break;
	}
}

static int modem_uart_start_async_rx(void)
{
	int err;

	s_modem_rx_active = true;
	s_modem_rx_overflow = false;
	ring_buf_reset(&s_modem_rx_ring);
	modem_uart_clear_rx_signal();
	modem_uart_clear_rx_disabled_signal();

	err = uart_callback_set(s_cat1_uart, modem_uart_callback, NULL);
	if (err < 0) {
		LOG_ERR("uart_callback_set failed for CAT1 RX: %d", err);
		s_modem_rx_active = false;
		return err;
	}

	err = modem_uart_restart_async_rx();
	if (err < 0) {
		s_modem_rx_active = false;
		return err;
	}

	LOG_INF("CAT1 UART async RX ready for AT stage");
	return 0;
}

static int modem_uart_stop_async_rx(void)
{
    s_modem_rx_active = false;
    modem_uart_clear_rx_disabled_signal();
    int err = uart_rx_disable(s_cat1_uart);
    bool disabled = err == 0 && k_sem_take(&s_modem_rx_disabled_sem, K_MSEC(300)) == 0;
    err = session_uart_handoff_result(err, disabled);
    if (err < 0) { return err; }
    modem_uart_clear_rx_signal();
    ring_buf_reset(&s_modem_rx_ring);
    return 0;
}

static int configure_modem_uart(unsigned baudrate)
{
	struct uart_config uart_cfg = {
		.baudrate = baudrate,
		.parity = UART_CFG_PARITY_NONE,
		.stop_bits = UART_CFG_STOP_BITS_1,
		.data_bits = UART_CFG_DATA_BITS_8,
		.flow_ctrl = UART_CFG_FLOW_CTRL_NONE,
	};
	int err;

	if (!device_is_ready(s_cat1_uart)) {
		LOG_ERR("PPP UART device is not ready");
		return -ENODEV;
	}

	err = uart_configure(s_cat1_uart, &uart_cfg);
	if (err < 0) {
		LOG_ERR("uart_configure failed: %d", err);
		return err;
	}

	err = modem_uart_start_async_rx();
	if (err < 0) {
		return err;
	}

	LOG_INF("Configured PPP UART at %u baud with flow control disabled",
		baudrate);
	return 0;
}

static void modem_uart_flush_rx(void)
{
	ring_buf_reset(&s_modem_rx_ring);
	s_modem_rx_overflow = false;
	modem_uart_clear_rx_signal();
}

static int modem_uart_send_text(const char *text)
{
	size_t length = strlen(text);

	for (size_t i = 0; i < length; ++i) {
		uart_poll_out(s_cat1_uart, (unsigned char)text[i]);
	}

	return 0;
}

static int modem_uart_wait_for_response(const char *expect, char *response,
					size_t response_size, int32_t timeout_ms)
{
	size_t response_len = 0U;
	int64_t deadline = k_uptime_get() + timeout_ms;

	if (response_size == 0U) {
		return -EINVAL;
	}

	response[0] = '\0';

	while (k_uptime_get() < deadline) {
		if (response_len + 1U < response_size) {
			uint32_t space = response_size - 1U - response_len;
			uint32_t got = ring_buf_get(&s_modem_rx_ring, (uint8_t *)&response[response_len],
						    space);

			if (got > 0U) {
				response_len += got;
				response[response_len] = '\0';
			}
		}

		if ((expect != NULL) && (strstr(response, expect) != NULL)) {
			if (s_modem_rx_overflow) {
				LOG_WRN("CAT1 RX overflow occurred during response capture");
				s_modem_rx_overflow = false;
			}
			return 0;
		}

		if (strstr(response, "\r\nERROR\r\n") != NULL || session_at_has_cme_error(response)) {
			return -EIO;
		}

		(void)k_sem_take(&s_modem_rx_sem, K_MSEC(20));
	}

	LOG_WRN("等候模组应答超时，已捕获 %u 字节", (unsigned)response_len);
	return -ETIMEDOUT;
}

static int at_command_expect(const char *command, const char *expect, char *response,
			     size_t response_size, int32_t timeout_ms)
{
	int err;

	LOG_INF("AT -> %s", command);
	modem_uart_flush_rx();
	(void)modem_uart_send_text(command);
	(void)modem_uart_send_text("\r\n");

	err = modem_uart_wait_for_response(expect, response, response_size, timeout_ms);
	if (err == 0) {
		LOG_INF("AT <- %s", response);
	} else {
		LOG_WRN("AT response timeout/error (%d): %s", err, response);
	}

	return err;
}

static int modem_precheck_generic_at(void)
{
	char response[256];
	int err;

	err = at_command_expect("AT", "OK", response, sizeof(response), MODEM_AT_TIMEOUT_MS);
	if (err < 0) {
		return err;
	}

	err = at_command_expect("ATE0", "OK", response, sizeof(response), MODEM_AT_TIMEOUT_MS);
	if (err < 0) {
		return err;
	}

	return 0;
}

static int modem_check_sim(void)
{
    char response[256];
    int status = -EIO;
    for (unsigned attempt = 0; attempt < 3; ++attempt) {
        int err = at_command_expect("AT+CPIN?", "OK", response, sizeof(response),
                                    MODEM_AT_TIMEOUT_MS);
        status = err == -ETIMEDOUT ? err : session_sim_status(response);
        if (status == 0) {
            return 0;
        }
        if (status != -ENODEV && status != -EAGAIN && status != -ETIMEDOUT) {
            break;
        }
        if (attempt < 2) {
            k_msleep(1000);
        }
    }
    if (status == -ENODEV) {
        LOG_ERR("模组未识别 SIM（CPIN CME 10）");
    } else if (status == -EACCES) {
        LOG_ERR("SIM 需要 PIN 或 PUK，未自动输入");
    } else {
        LOG_ERR("读取 SIM 就绪状态失败: %d", status);
    }
    return status;
}

static int modem_wait_for_network_registration(void)
{
	char response[256];

	const bool badge = !IS_ENABLED(CONFIG_BADGE_REFERENCE_DK);
	const int initial_attempts = badge ? 45 : 6;
	int attempts = initial_attempts;
	for (int attempt = 0; attempt < attempts; ++attempt) {
		int err = at_command_expect("AT+CEREG?", "OK", response, sizeof(response),
					    MODEM_AT_TIMEOUT_MS);

		int status = err == 0 ? session_cereg_status(response) : err;
		if (session_cell_registered(status)) {
			LOG_INF("CAT1 network registration is ready");
			return 0;
		}

		if (badge && attempt + 1 == initial_attempts && status == 2) {
			attempts = 150;
			LOG_INF("CAT1 仍在搜网，延长注册观察至最多 %d 次", attempts);
		}
		LOG_INF("CAT1 尚未注册，状态 %d，第 %d/%d 次", status, attempt + 1, attempts);
		if (attempt >= initial_attempts && status != 2) {
			break;
		}
		k_sleep(K_MSEC(1000));
	}

	/* 只查询状态，保留失败现场。 */
	const char *const diagnostics[] = {"AT+CPIN?", "AT+CFUN?", "AT+CSQ", "AT+CGATT?"};
	for (size_t index = 0; index < ARRAY_SIZE(diagnostics); index++) {
		(void)at_command_expect(diagnostics[index], "OK", response, sizeof(response),
					MODEM_AT_TIMEOUT_MS);
	}
	if (badge) {
		(void)at_command_expect("AT+CESQ", "OK", response, sizeof(response), MODEM_AT_TIMEOUT_MS);
		(void)at_command_expect("AT+COPS?", "OK", response, sizeof(response), MODEM_AT_TIMEOUT_MS);
	}
	return -ETIMEDOUT;
}

static void modem_best_effort_escape_data_mode(void)
{
	LOG_INF("TX -> +++ (no CRLF) before PPP AT stage");
	k_sleep(K_MSEC(MODEM_ESCAPE_GUARD_MS));
	modem_uart_flush_rx();
	(void)modem_uart_send_text("+++");
	LOG_INF("Waiting %d ms after pre-reset +++", MODEM_PRE_RESET_DELAY_MS);
	k_sleep(K_MSEC(MODEM_PRE_RESET_DELAY_MS));
}

static void modem_wait_for_rdy_banner(void)
{
	char response[256];
	int err;

	err = modem_uart_wait_for_response("RDY", response, sizeof(response), MODEM_RDY_TIMEOUT_MS);
	if (err == 0) {
		LOG_INF("AT <- %s", response);
	} else {
		LOG_WRN("No RDY banner captured, continuing with AT verification");
	}
}

static void modem_reset_on_boot(void)
{
	LOG_INF("TX -> AT+ECRST");
	modem_uart_flush_rx();
	(void)modem_uart_send_text("AT+ECRST\r\n");
	LOG_INF("Waiting %d ms after CAT1 reset command", MODEM_POST_RESET_WAIT_MS);
	k_sleep(K_MSEC(MODEM_POST_RESET_WAIT_MS));
}

static int app_modem_enter_ppp_mode(void)
{
	char response[256];
	int err;

	if (!IS_ENABLED(CONFIG_BADGE_REFERENCE_DK)) {
		err = modem_check_sim();
		if (err < 0) {
			return err;
		}
	}
	err = modem_wait_for_network_registration();
	if (err < 0) {
		LOG_ERR("CAT1 is not registered to network");
		return err;
	}

	err = at_command_expect("AT+CGDCONT=1,\"IP\"", "OK", response, sizeof(response),
				MODEM_AT_TIMEOUT_MS);
	if (err < 0) {
		return err;
	}

	err = at_command_expect("AT+CGDCONT?", "+CGDCONT: 1,\"IP\"", response, sizeof(response),
				MODEM_AT_TIMEOUT_MS);
	if (err < 0) {
		return err;
	}

	err = at_command_expect("AT+ECNETDEVCTL?", "+ECNETDEVCTL:", response, sizeof(response),
				MODEM_AT_TIMEOUT_MS);
	if (err < 0) {
		return err;
	}

	err = at_command_expect("AT+CGPADDR", "+CGPADDR:", response, sizeof(response),
				MODEM_AT_TIMEOUT_MS);
	if (err < 0) {
		LOG_WRN("CGPADDR query failed before PPP dialing (%d)", err);
	}

	LOG_INF("Starting CAT1 PPP dial with ATD*99#");
	modem_uart_flush_rx();
	(void)modem_uart_send_text("ATD*99#\r\n");

	err = modem_uart_wait_for_response("CONNECT", response, sizeof(response),
					   MODEM_DIAL_TIMEOUT_MS);
	if (err < 0) {
		LOG_ERR("PPP dial did not reach CONNECT: %s", response);
		return err;
	}

	LOG_INF("CAT1 dial entered PPP data mode");
#if !defined(CONFIG_BADGE_REFERENCE_DK)
	s_data_mode = true;
#endif
	return 0;
}

#if !defined(CONFIG_BADGE_REFERENCE_DK)
static int modem_probe_baud(void *ctx, unsigned baudrate)
{
    ARG_UNUSED(ctx);
    int err = modem_uart_stop_async_rx();
    if (err < 0) {
        return err;
    }
    err = configure_modem_uart(baudrate);
    if (err < 0) {
        return err;
    }
    k_msleep(MODEM_UART_SETTLE_MS);
    char response[256];
    err = at_command_expect("AT", "\r\nOK\r\n", response, sizeof(response), 800);
    if (err == 0) {
        LOG_INF("检测到模组 UART 速率 %u baud", baudrate);
        err = modem_precheck_generic_at();
    }
    return err;
}
#endif

static int modem_prepare_for_ppp(void)
{
	int err;

	err = configure_modem_uart(CAT1_UART_RUNTIME_BAUDRATE);
	if (err < 0) {
		return err;
	}

	k_sleep(K_MSEC(MODEM_UART_SETTLE_MS));
	modem_best_effort_escape_data_mode();
	modem_reset_on_boot();
	modem_wait_for_rdy_banner();

	err = modem_precheck_generic_at();
	if (err < 0) {
		LOG_WRN("Generic AT pre-check failed after reset (%d)", err);
		LOG_WRN("Retrying AT pre-check after second +++ recovery attempt");
		modem_best_effort_escape_data_mode();
		err = modem_precheck_generic_at();
#if !defined(CONFIG_BADGE_REFERENCE_DK)
		if (err == -ETIMEDOUT) {
			const unsigned fallback_rates[] = {115200, 921600, 460800, 230400, 57600, 9600};
			err = session_probe_baud(modem_probe_baud, NULL, CAT1_UART_RUNTIME_BAUDRATE,
						 fallback_rates, ARRAY_SIZE(fallback_rates));
		}
#endif
		if (err < 0) {
			LOG_WRN("If the module is already in data mode this can be expected, otherwise verify the CAT1 AT wiring first");
			return err;
		}
	}

	LOG_INF("Generic AT pre-check passed");
	return app_modem_enter_ppp_mode();
}

static void log_ppp_ipv4_address(void)
{
	struct net_in_addr *addr;
	char ipv4_text[16];

	addr = net_if_ipv4_get_global_addr(s_ppp_iface, NET_ADDR_PREFERRED);
	if (addr == NULL) {
		LOG_WRN("PPP IPv4 address is not available yet");
		return;
	}

	if (net_addr_ntop(AF_INET, addr, ipv4_text, sizeof(ipv4_text)) == NULL) {
		LOG_WRN("Failed to format PPP IPv4 address");
		return;
	}

	LOG_INF("PPP IPv4 address: %s", ipv4_text);
}

static int wait_for_l4_connected(void)
{
	uint32_t events;

	events = k_event_wait(&s_app_events, APP_EVT_L4_CONNECTED, false,
			       K_MSEC(PPP_CONNECT_TIMEOUT_MS));
	if ((events & APP_EVT_L4_CONNECTED) == 0U) {
		return -ETIMEDOUT;
	}

	return 0;
}

static int bring_up_ppp_link(void)
{
	int err;

	k_event_clear(&s_app_events, APP_EVT_PPP_CARRIER_ON | APP_EVT_PPP_CARRIER_OFF |
				     APP_EVT_PPP_PHASE_RUNNING | APP_EVT_PPP_PHASE_DEAD |
				     APP_EVT_L4_CONNECTED | APP_EVT_L4_DISCONNECTED |
				     APP_EVT_IF_UP | APP_EVT_IF_DOWN);

	err = modem_uart_stop_async_rx();
	if (err < 0) {
		return err;
	}
	err = net_if_up(s_ppp_iface);
	if ((err < 0) && (err != -EALREADY)) {
		LOG_ERR("net_if_up(ppp) failed: %d", err);
		return err;
	}

	conn_mgr_mon_resend_status();
#if !defined(CONFIG_BADGE_REFERENCE_DK)
	s_ppp_started = true;
#endif
	return wait_for_l4_connected();
}

#if !defined(CONFIG_BADGE_REFERENCE_DK)
/* 只有 PPP 已交还串口才允许切回 AT。Q 系列手册 11.1：OK 仅表示受理。 */
static int request_modem_shutdown(void)
{
    char response[MODEM_RX_BUF_SIZE] = {0};
    int err = 0;
    if (!device_is_ready(s_cat1_uart)) { return -ENODEV; }
    if (s_ppp_started) {
        err = net_if_down(s_ppp_iface);
        if (err && err != -EALREADY) { return err; }
        /* 等待 PPP 异步 RX 停止及可能已排队的恢复工作。 */
        k_msleep(MODEM_ESCAPE_GUARD_MS);
        if (uart_rx_disable(s_cat1_uart) != -EFAULT) { return -EBUSY; }
        err = modem_uart_start_async_rx();
        if (err) { return err; }
    }
    if (!s_modem_rx_active) { return -EBUSY; }
    if (s_data_mode) {
        if (!s_ppp_started) { k_msleep(MODEM_ESCAPE_GUARD_MS); }
        modem_uart_flush_rx();
        (void)modem_uart_send_text("+++");
        k_msleep(MODEM_ESCAPE_GUARD_MS);
    }
    err = at_command_expect("AT", "\r\nOK\r\n", response, sizeof(response), MODEM_AT_TIMEOUT_MS);
    if (err) { return err; }
    return at_command_expect("AT+QPOWD=1", "POWERED DOWN", response, sizeof(response),
                             MODEM_SHUTDOWN_MS);
}
#endif

int modem_link_open(void *ctx)
{
    ARG_UNUSED(ctx);
    s_ppp_iface = get_ppp_iface();
    if (s_ppp_iface == NULL) { return -ENODEV; }
#if !defined(CONFIG_BADGE_REFERENCE_DK)
    int power_err = badge_power_start();
    if (power_err) { return power_err; }
#else
    LOG_INF("外部模组供电模式");
#endif
    int err = modem_prepare_for_ppp();
    if (err < 0) { return err; }
    err = bring_up_ppp_link();
    if (err == 0) {
        log_ppp_ipv4_address();
        reduce_ppp_log_verbosity_after_linkup();
    }
    return err;
}

void modem_link_close(void *ctx)
{
    ARG_UNUSED(ctx);
#if defined(CONFIG_BADGE_REFERENCE_DK)
    if (s_ppp_iface != NULL) { (void)net_if_down(s_ppp_iface); }
    if (s_modem_rx_active) { (void)modem_uart_stop_async_rx(); }
#else
    if (!badge_power_active()) { return; }
    int shutdown = request_modem_shutdown();
    int rx = s_modem_rx_active ? modem_uart_stop_async_rx() : 0;
    int off = badge_power_finish(!shutdown && !rx);
    s_close_error = shutdown ? shutdown : (rx ? rx : off);
    if (s_close_error) {
        LOG_ERR("关机异常 AT=%d RX=%d EN/保护锁=%d，请检查实物及供电", shutdown, rx, off);
    } else {
        LOG_INF("模组关机已确认，蜂窝电源已释放，上电锁已解除");
    }
#endif
}

int modem_close_error(void)
{
    return s_close_error;
}

