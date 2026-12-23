#include "session.h"
#include "badge_clock.h"
#include "ws_config.h"
#include "modem.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/websocket.h>
#include <zephyr/posix/fcntl.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(badge_ws, LOG_LEVEL_INF);
static uint8_t handshake_buffer[2048];
static char host_header[256];

static int tcp_open(void *ctx)
{
    ARG_UNUSED(ctx);
    if (modem_power_fault()) { return modem_power_fault(); }
    struct zsock_addrinfo hints = { .ai_family = AF_INET, .ai_socktype = SOCK_STREAM };
    struct zsock_addrinfo *addresses = NULL;
    char port[6];
    snprintf(port, sizeof(port), "%u", CONFIG_BADGE_WS_PORT);
    const uint32_t start_ms = k_uptime_get_32();
    int err = zsock_getaddrinfo(CONFIG_BADGE_WS_HOST, port, &hints, &addresses);
    const uint32_t elapsed_ms = k_uptime_get_32() - start_ms;
    if (0 != err) {
        LOG_ERR("DNS failed: %d elapsed_ms=%u", err, elapsed_ms);
        return -EHOSTUNREACH;
    }
    LOG_INF("DNS resolved elapsed_ms=%u", elapsed_ms);
    int fd = -1, result = -EHOSTUNREACH;
    for (struct zsock_addrinfo *a = addresses; a != NULL; a = a->ai_next) {
        if (modem_power_fault()) { result = modem_power_fault(); break; }
        fd = zsock_socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd < 0) { result = -errno; continue; }
        /* 用非阻塞connect和poll限制TCP建连时间。 */
        int flags = zsock_fcntl(fd, F_GETFL, 0);
        if (flags < 0 || zsock_fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
            result = -errno; goto next_address;
        }
        int status = zsock_connect(fd, a->ai_addr, a->ai_addrlen);
        if (status < 0 && errno != EINPROGRESS) { result = -errno; goto next_address; }
        if (status < 0) {
            struct zsock_pollfd pollfd = {.fd=fd, .events=ZSOCK_POLLOUT};
            status = zsock_poll(&pollfd, 1, CONFIG_BADGE_WS_TIMEOUT_MS);
            if (status <= 0) { result = status == 0 ? -ETIMEDOUT : -errno; goto next_address; }
            int socket_error = 0;
            socklen_t size = sizeof(socket_error);
            if (zsock_getsockopt(fd, SOL_SOCKET, SO_ERROR, &socket_error, &size) < 0) {
                result = -errno; goto next_address;
            }
            if (socket_error != 0) { result = -socket_error; goto next_address; }
        }
        if (zsock_fcntl(fd, F_SETFL, flags) < 0) { result = -errno; goto next_address; }
        zsock_freeaddrinfo(addresses);
        return fd;
next_address:
        zsock_close(fd);
        fd = -1;
    }
    zsock_freeaddrinfo(addresses);
    return result;
}

static int ws_open(void *ctx, int tcp)
{
    ARG_UNUSED(ctx);
    if (modem_power_fault()) { return modem_power_fault(); }
    int length = snprintf(host_header, sizeof(host_header), "%s:%u",
                          CONFIG_BADGE_WS_HOST, CONFIG_BADGE_WS_PORT);
    if (length < 0 || (size_t)length >= sizeof(host_header)) { return -ENAMETOOLONG; }
    const char *headers[] = {CONFIG_BADGE_WS_EXTRA_HEADER, NULL};
    struct websocket_request request = {
        .host=host_header, .url=CONFIG_BADGE_WS_PATH,
        .tmp_buf=handshake_buffer, .tmp_buf_len=sizeof(handshake_buffer),
        .optional_headers=CONFIG_BADGE_WS_EXTRA_HEADER[0] ? headers : NULL,
    };
    int fd = websocket_connect(tcp, &request, CONFIG_BADGE_WS_TIMEOUT_MS, NULL);
    if (fd >= 0) { LOG_INF("WebSocket handshake OK"); }
    return fd;
}

static int send_text(void *ctx, int ws, const char *text, size_t length)
{
    ARG_UNUSED(ctx);
    if (modem_power_fault()) { return modem_power_fault(); }
    return websocket_send_msg(ws, (const uint8_t *)text, length,
                             WEBSOCKET_OPCODE_DATA_TEXT, true, true,
                             CONFIG_BADGE_WS_TIMEOUT_MS);
}

static void ws_close(void *ctx, int ws, int tcp)
{
    ARG_UNUSED(ctx);
    /* 先限时发送Close，再shutdown底层，避免SDK disconnect中的无限发送等待。 */
    if (!modem_power_fault()) {
        (void)websocket_send_msg(ws, NULL, 0, WEBSOCKET_OPCODE_CLOSE, true, true,
                                 CONFIG_BADGE_WS_TIMEOUT_MS);
    }
    (void)zsock_shutdown(tcp, ZSOCK_SHUT_RDWR);
    (void)websocket_disconnect(ws);
}

static void tcp_close(void *ctx, int tcp)
{
    ARG_UNUSED(ctx);
    (void)zsock_close(tcp);
}

static int run_once(void)
{
    const struct session_ops ops = {
        .link_open = modem_link_open, .tcp_open = tcp_open, .ws_open = ws_open,
        .send_text = send_text, .ws_close = ws_close, .tcp_close = tcp_close,
        .link_close = modem_link_close,
#if !defined(CONFIG_BADGE_REFERENCE_DK)
        .start_monitor = modem_start_monitor,
#endif
    };
    int valid = session_validate(CONFIG_BADGE_WS_HOST, CONFIG_BADGE_WS_PORT,
                                CONFIG_BADGE_WS_PATH, CONFIG_BADGE_WS_TEXT,
                                CONFIG_BADGE_WS_EXTRA_HEADER);
    if (valid < 0) {
        LOG_ERR("Invalid WebSocket config: %d", valid);
        return valid;
    }
    LOG_INF("Starting single PPP + WebSocket session");
    int result = session_run(&ops, NULL, CONFIG_BADGE_WS_TEXT);
#if !defined(CONFIG_BADGE_REFERENCE_DK)
    if (result == 0) {
        /* 监测已接管，直到保护触发才释放。不能在此再次拨号或发送。 */
        result = modem_monitor_loop();
        modem_link_close(NULL);
    }
#endif
    if (modem_power_fault()) {
        LOG_ERR("Session stopped by power protection: %d, M20B running, no retry",
                modem_power_fault());
        return modem_power_fault();
    }
    if (result == 0) {
        LOG_INF("Text sent, session complete, M20B running. Verify server receipt separately.");
    } else {
        LOG_ERR("Session failed: %d, no retry, M20B running", result);
    }
    return result;
}

int main(void)
{
    const int result = run_once();

#if defined(CONFIG_BADGE_REFERENCE_DK)
    return result;
#else
    /* 业务只运行一次。无论成功、被拦截或保护退出，都让主控继续调度和输出。 */
    for (;;) {
        LOG_INF("M20B alive uptime_s=%lld session_rc=%d power_rc=%d",
                (long long)(k_uptime_get() / 1000), result, modem_power_fault());
        k_sleep(K_SECONDS(30));
    }
#endif
}
