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
#include <zephyr/net/dns_resolve.h>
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

/* 硬件已由监测线程立即隔离。业务只读本轮故障，不得重新初始化或重拨。 */
int modem_power_fault(void)
{
#if defined(CONFIG_BADGE_REFERENCE_DK)
    return 0;
#else
    return badge_power_fault();
#endif
}

LOG_MODULE_REGISTER(badge_ppp, LOG_LEVEL_INF);
#define CAT1_UART_NODE DT_CHOSEN(zephyr_ppp_uart)
#define CAT1_UART_RUNTIME_BAUDRATE CONFIG_BADGE_MODEM_BAUDRATE
#define MODEM_AT_TIMEOUT_MS 2000
#define SIGNAL_INTERVAL_MS 5000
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
	if (modem_power_fault()) { return modem_power_fault(); }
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
		if (s_modem_rx_active && !modem_power_fault()) {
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
	if (modem_power_fault()) { return modem_power_fault(); }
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
	if (modem_power_fault()) { return modem_power_fault(); }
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
	if (modem_power_fault()) { return modem_power_fault(); }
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

/* 长等待按原截止时间分段，保护触发后不再安排后续 AT 动作。 */
static int modem_wait_powered(int32_t duration_ms)
{
	const int64_t deadline = k_uptime_get() + duration_ms;
	while (!modem_power_fault()) {
		const int64_t remaining = deadline - k_uptime_get();
		if (remaining <= 0) { return 0; }
		k_msleep((int32_t)MIN(remaining, 20));
	}
	return modem_power_fault();
}

static int modem_uart_send_text(const char *text)
{
	size_t length = strlen(text);

	for (size_t i = 0; i < length; ++i) {
		/* 仅保护单字节提交，避免检查与写入之间被关断线程打断。 */
		k_sched_lock();
		int fault = modem_power_fault();
		if (!fault) { uart_poll_out(s_cat1_uart, (unsigned char)text[i]); }
		k_sched_unlock();
		if (fault) { return fault; }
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
		if (modem_power_fault()) { return modem_power_fault(); }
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

	if (modem_power_fault()) { return modem_power_fault(); }
	LOG_WRN("AT timeout, received %u bytes", (unsigned)response_len);
	return -ETIMEDOUT;
}

static int at_exchange(const char *command, const char *expect, char *response,
                       size_t response_size, int32_t timeout_ms)
{
	int err;

	response[0] = '\0';
	if (modem_power_fault()) { return modem_power_fault(); }
	modem_uart_flush_rx();
	err = modem_uart_send_text(command);
	if (!err) { err = modem_uart_send_text("\r\n"); }
	if (err) { return err; }

	err = modem_uart_wait_for_response(expect, response, response_size, timeout_ms);
	if (modem_power_fault()) { return modem_power_fault(); }
	return err;
}

static int at_command_expect(const char *command, const char *expect, char *response,
			     size_t response_size, int32_t timeout_ms)
{
	LOG_INF("AT -> %s", command);
	int err = at_exchange(command, expect, response, response_size, timeout_ms);
	if (modem_power_fault() || strstr(response, "+ECICCID:")) { return err; }
	if (err == 0) {
		LOG_INF("AT <- %s", response);
	} else {
		LOG_WRN("AT response timeout/error (%d): %s", err, response);
	}

	return err;
}

#if !defined(CONFIG_BADGE_REFERENCE_DK)
static void log_sim_iccid(void)
{
    char response[256], id[21];
    /* 卡号只通过校验后的专用日志输出，超时或异常不回显原始缓冲。 */
    int err = at_exchange("AT+ECICCID", "\r\nOK\r\n", response, sizeof(response), 5000);
    if (!err) { err = session_iccid(response, id, sizeof(id)); }
    if (err) {
        LOG_WRN("CAT1 ICCID unavailable rc=%d", err);
    } else {
        LOG_INF("CAT1 ICCID=%s", id);
    }
}

static void log_signal_sample(const char *stage)
{
    char response[256], quality[64];
    int csq = at_exchange("AT+CSQ", "\r\nOK\r\n", response, sizeof(response),
                          MODEM_AT_TIMEOUT_MS);
    if (modem_power_fault()) { return; }
    if (!csq) { csq = session_csq(response, quality, sizeof(quality)); }
    int reg = at_exchange("AT+CEREG?", "\r\nOK\r\n", response, sizeof(response),
                          MODEM_AT_TIMEOUT_MS);
    if (modem_power_fault()) { return; }
    if (!reg) { reg = session_cereg_status(response); }
    const char *state = reg < 0 ? "unknown" :
                        (session_cell_registered(reg) ? "registered" : "not_registered");
    LOG_INF("CAT1 signal %s %s csq_rc=%d CEREG=%d state=%s", stage,
            csq ? "CSQ=unknown RSSI=unknown" : quality, csq, reg, state);
}
#endif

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
        if (modem_power_fault()) { return modem_power_fault(); }
        status = err == -ETIMEDOUT ? err : session_sim_status(response);
        if (status == 0) {
            return 0;
        }
        if (status != -ENODEV && status != -EAGAIN && status != -ETIMEDOUT) {
            break;
        }
        if (attempt < 2) {
            if (modem_wait_powered(1000)) { return modem_power_fault(); }
        }
    }
    if (status == -ENODEV) {
        LOG_ERR("SIM not detected (CPIN CME 10)");
    } else if (status == -EACCES) {
        LOG_ERR("SIM requires PIN or PUK");
    } else {
        LOG_ERR("SIM check failed: %d", status);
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

		if (modem_power_fault()) { return modem_power_fault(); }
		int status = err == 0 ? session_cereg_status(response) : err;
		if (session_cell_registered(status)) {
			LOG_INF("CAT1 network registration is ready");
			return 0;
		}

		if (badge && attempt + 1 == initial_attempts && status == 2) {
			attempts = 150;
			LOG_INF("CAT1 searching, extending registration to %d attempts", attempts);
		}
		LOG_INF("CAT1 not registered, status=%d attempt=%d/%d", status, attempt + 1, attempts);
		if (attempt >= initial_attempts && status != 2) {
			break;
		}
		if (modem_wait_powered(1000)) { return modem_power_fault(); }
	}

	/* 只查询状态，保留失败现场。 */
	const char *const diagnostics[] = {"AT+CPIN?", "AT+CFUN?", "AT+CSQ", "AT+CGATT?"};
	for (size_t index = 0; index < ARRAY_SIZE(diagnostics); index++) {
		if (modem_power_fault()) { return modem_power_fault(); }
		(void)at_command_expect(diagnostics[index], "OK", response, sizeof(response),
					MODEM_AT_TIMEOUT_MS);
	}
	if (badge) {
		(void)at_command_expect("AT+CESQ", "OK", response, sizeof(response), MODEM_AT_TIMEOUT_MS);
		(void)at_command_expect("AT+COPS?", "OK", response, sizeof(response), MODEM_AT_TIMEOUT_MS);
	}
	return -ETIMEDOUT;
}

static int modem_escape_data_mode(void)
{
	int err = modem_wait_powered(MODEM_ESCAPE_GUARD_MS);
	if (err) { return err; }
	modem_uart_flush_rx();
	err = modem_uart_send_text("+++");
	if (err) { return err; }
	LOG_INF("TX -> +++ (no CRLF) before PPP AT stage");
	return modem_wait_powered(MODEM_PRE_RESET_DELAY_MS);
}

static int modem_reset_on_boot(void)
{
	char response[256];
	modem_uart_flush_rx();
	int err = modem_uart_send_text("AT+ECRST\r\n");
	if (err) { return err; }
	LOG_INF("TX -> AT+ECRST");
	err = modem_wait_powered(MODEM_POST_RESET_WAIT_MS);
	if (err) { return err; }
	err = modem_uart_wait_for_response("RDY", response, sizeof(response), MODEM_RDY_TIMEOUT_MS);
	if (modem_power_fault()) { return modem_power_fault(); }
	if (err == 0) {
		LOG_INF("AT <- %s", response);
	} else {
		LOG_WRN("No RDY banner captured, continuing with AT verification");
	}
	return 0;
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
#if !defined(CONFIG_BADGE_REFERENCE_DK)
	log_sim_iccid();
	if (modem_power_fault()) { return modem_power_fault(); }
#endif
	err = modem_wait_for_network_registration();
	if (modem_power_fault()) { return modem_power_fault(); }
	if (err < 0) {
		LOG_ERR("CAT1 is not registered to network");
		return err;
	}

#if !defined(CONFIG_BADGE_REFERENCE_DK)
	log_signal_sample("pre_dial");
	if (modem_power_fault()) { return modem_power_fault(); }
#endif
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
		if (modem_power_fault()) { return modem_power_fault(); }
		LOG_WRN("CGPADDR query failed before PPP dialing (%d)", err);
	}

	modem_uart_flush_rx();
	err = modem_uart_send_text("ATD*99#\r\n");
	if (err) { return err; }
	LOG_INF("Starting CAT1 PPP dial with ATD*99#");

	err = modem_uart_wait_for_response("CONNECT", response, sizeof(response),
					   MODEM_DIAL_TIMEOUT_MS);
	if (modem_power_fault()) { return modem_power_fault(); }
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
    if (modem_wait_powered(MODEM_UART_SETTLE_MS)) { return modem_power_fault(); }
    char response[256];
    err = at_command_expect("AT", "\r\nOK\r\n", response, sizeof(response), 800);
    if (err == 0) {
        LOG_INF("Detected CAT1 UART at %u baud", baudrate);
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

	err = modem_wait_powered(MODEM_UART_SETTLE_MS);
	if (!err) { err = modem_escape_data_mode(); }
	if (!err) { err = modem_reset_on_boot(); }
	if (err) { return err; }

	err = modem_precheck_generic_at();
	if (err < 0) {
		if (modem_power_fault()) { return modem_power_fault(); }
		LOG_WRN("Generic AT pre-check failed after reset (%d)", err);
		LOG_WRN("Retrying AT pre-check after second +++ recovery attempt");
		err = modem_escape_data_mode();
		if (err) { return err; }
		err = modem_precheck_generic_at();
		if (modem_power_fault()) { return modem_power_fault(); }
#if !defined(CONFIG_BADGE_REFERENCE_DK)
		if (err == -ETIMEDOUT) {
			const unsigned fallback_rates[] = {115200, 921600, 460800, 230400, 57600, 9600};
			err = session_probe_baud(modem_probe_baud, NULL, CAT1_UART_RUNTIME_BAUDRATE,
						 fallback_rates, ARRAY_SIZE(fallback_rates));
		}
#endif
		if (err < 0) {
			if (modem_power_fault()) { return modem_power_fault(); }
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

static void log_ppp_dns_servers(void)
{
	struct dns_resolve_context *ctx = dns_resolve_get_default();
	const int if_index = net_if_get_by_iface(s_ppp_iface);
	struct net_in_addr servers[CONFIG_DNS_RESOLVER_MAX_SERVERS] = {0};
	size_t count = 0;

	/* 只复制本接口协商且已启用的地址。诊断不等待解析器，也不在锁内打印。 */
	if (0 != k_mutex_lock(&ctx->lock, K_NO_WAIT)) {
		LOG_WRN("PPP DNS snapshot busy");
		return;
	}
	for (size_t i = 0; i < ARRAY_SIZE(ctx->servers) && count < ARRAY_SIZE(servers); ++i) {
		const struct dns_server *server = &ctx->servers[i];

		if (DNS_SOURCE_PPP == server->source && if_index == server->if_index &&
		    0 <= server->sock && NET_AF_INET == server->dns_server.sa_family) {
			servers[count++] = net_sin(&server->dns_server)->sin_addr;
		}
	}
	k_mutex_unlock(&ctx->lock);

	if (0 == count) {
		LOG_WRN("PPP DNS: no active IPv4 server");
	}
	for (size_t i = 0; i < count; ++i) {
		char text[NET_INET_ADDRSTRLEN] = {0};

		if (NULL != net_addr_ntop(NET_AF_INET, &servers[i], text, sizeof(text))) {
			LOG_INF("PPP DNS server: %s", text);
		}
	}
}

static int wait_for_l4_connected(void)
{
	const int64_t deadline = k_uptime_get() + PPP_CONNECT_TIMEOUT_MS;

	while (!modem_power_fault()) {
		int64_t left = deadline - k_uptime_get();
		if (left <= 0) { return -ETIMEDOUT; }
		if (k_event_wait(&s_app_events, APP_EVT_L4_CONNECTED, false,
				 K_MSEC(MIN(left, 100)))) {
			return modem_power_fault();
		}
	}
	return modem_power_fault();
}

static int bring_up_ppp_link(void)
{
	if (modem_power_fault()) { return modem_power_fault(); }
	int err;

	k_event_clear(&s_app_events, APP_EVT_PPP_CARRIER_ON | APP_EVT_PPP_CARRIER_OFF |
				     APP_EVT_PPP_PHASE_RUNNING | APP_EVT_PPP_PHASE_DEAD |
				     APP_EVT_L4_CONNECTED | APP_EVT_L4_DISCONNECTED |
				     APP_EVT_IF_UP | APP_EVT_IF_DOWN);

	err = modem_uart_stop_async_rx();
	if (err < 0) {
		return err;
	}
	if (modem_power_fault()) { return modem_power_fault(); }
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
/* 交接失败时清理路径不再重复抢占 PPP 的串口。 */
static int s_monitor_entry_error;

static int return_to_at(void)
{
	if (modem_power_fault()) { return modem_power_fault(); }
    char response[MODEM_RX_BUF_SIZE] = {0};
    int err = 0;
    if (!device_is_ready(s_cat1_uart)) { return -ENODEV; }
    if (s_ppp_started) {
        err = net_if_down(s_ppp_iface);
        if (err && err != -EALREADY) { return err; }
        /* 等待 PPP 异步 RX 停止及可能已排队的恢复工作。 */
        if (modem_wait_powered(MODEM_ESCAPE_GUARD_MS)) { return modem_power_fault(); }
        if (uart_rx_disable(s_cat1_uart) != -EFAULT) { return -EBUSY; }
        err = modem_uart_start_async_rx();
        if (err) { return err; }
    }
    if (!s_modem_rx_active) { return -EBUSY; }
    if (s_data_mode) {
        if (!s_ppp_started && modem_wait_powered(MODEM_ESCAPE_GUARD_MS)) { return modem_power_fault(); }
        modem_uart_flush_rx();
        err = modem_uart_send_text("+++");
        if (err) { return err; }
        if (modem_wait_powered(MODEM_ESCAPE_GUARD_MS)) { return modem_power_fault(); }
    }
    err = at_command_expect("AT", "\r\nOK\r\n", response, sizeof(response), MODEM_AT_TIMEOUT_MS);
    if (err) { return err; }
    s_ppp_started = false;
    s_data_mode = false;
    return 0;
}

int modem_start_monitor(void *ctx)
{
    ARG_UNUSED(ctx);
    LOG_INF("Text sent, releasing PPP. Verify server receipt separately.");
    int err = return_to_at();
    if (!err) { err = badge_power_enter_monitor(); }
    s_monitor_entry_error = err;
    if (err) {
        LOG_ERR("CAT1 monitor entry failed rc=%d", err);
        return err;
    }
    LOG_INF("CAT1 AT monitor active: interval_ms=%d power_timeout=off protection=on",
            SIGNAL_INTERVAL_MS);
    return 0;
}

int modem_monitor_loop(void)
{
    int64_t next = k_uptime_get();
    int64_t heartbeat = next;
    while (!modem_power_fault()) {
        log_signal_sample("monitor");
        if (modem_power_fault()) { break; }
        const int64_t now = k_uptime_get();
        if (now >= heartbeat) {
            LOG_INF("M20B alive uptime_s=%lld session_rc=0 power_rc=0 CAT1 monitoring",
                    (long long)(now / 1000));
            heartbeat += 30000;
        }
        /* 以采样起点计时，慢响应不造成补发风暴。 */
        do { next += SIGNAL_INTERVAL_MS; } while (next <= now);
        if (modem_wait_powered((int32_t)(next - now))) { break; }
    }
    return modem_power_fault();
}

static int request_modem_shutdown(void)
{
    if (s_monitor_entry_error) { return s_monitor_entry_error; }
    int err = return_to_at();
    if (err) { return err; }
    char response[MODEM_RX_BUF_SIZE];
    /* Q 系列手册 11.1：OK 仅表示受理。 */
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
    LOG_INF("External CAT1 supply");
#endif
    int err = modem_prepare_for_ppp();
    if (err < 0) { return err; }
    err = bring_up_ppp_link();
    if (err == 0) {
        log_ppp_ipv4_address();
        log_ppp_dns_servers();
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
    /* 保护发生后不再发送 +++ 或 QPOWD，只释放网络资源。 */
    if (modem_power_fault()) {
        if (s_ppp_started) { (void)net_if_down(s_ppp_iface); }
        s_modem_rx_active = false;
        s_close_error = badge_power_finish(false);
        return;
    }
    int shutdown = request_modem_shutdown();
    int rx = s_modem_rx_active ? modem_uart_stop_async_rx() : 0;
    int off = badge_power_finish(!shutdown && !rx);
    s_close_error = shutdown ? shutdown : (rx ? rx : off);
    if (s_close_error) {
        LOG_ERR("CAT1 shutdown error: AT=%d RX=%d power=%d", shutdown, rx, off);
    } else {
        LOG_INF("CAT1 shutdown confirmed, peripheral supply released, M20B running");
    }
#endif
}

int modem_close_error(void)
{
    return s_close_error;
}

