#include "session.h"
#include "badge_clock.h"
#include "ws_config.h"
#include "modem.h"
#include <errno.h>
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
    struct zsock_addrinfo hints = { .ai_family = AF_INET, .ai_socktype = SOCK_STREAM };
    struct zsock_addrinfo *addresses = NULL;
    char port[6];
    snprintf(port, sizeof(port), "%u", CONFIG_BADGE_WS_PORT);
    int err = zsock_getaddrinfo(CONFIG_BADGE_WS_HOST, port, &hints, &addresses);
    if (err != 0) { LOG_ERR("DNS失败: %d", err); return -EHOSTUNREACH; }
    int fd = -1, result = -EHOSTUNREACH;
    for (struct zsock_addrinfo *a = addresses; a != NULL; a = a->ai_next) {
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
    if (fd >= 0) { LOG_INF("WebSocket握手成功"); }
    return fd;
}

static int send_text(void *ctx, int ws, const char *text, size_t length)
{
    ARG_UNUSED(ctx);
    return websocket_send_msg(ws, (const uint8_t *)text, length,
                             WEBSOCKET_OPCODE_DATA_TEXT, true, true,
                             CONFIG_BADGE_WS_TIMEOUT_MS);
}

static void ws_close(void *ctx, int ws, int tcp)
{
    ARG_UNUSED(ctx);
    /* 先限时发送Close，再shutdown底层，避免SDK disconnect中的无限发送等待。 */
    (void)websocket_send_msg(ws, NULL, 0, WEBSOCKET_OPCODE_CLOSE, true, true,
                            CONFIG_BADGE_WS_TIMEOUT_MS);
    (void)zsock_shutdown(tcp, ZSOCK_SHUT_RDWR);
    (void)websocket_disconnect(ws);
}

static void tcp_close(void *ctx, int tcp)
{
    ARG_UNUSED(ctx);
    (void)zsock_close(tcp);
}

int main(void)
{
    const struct session_ops ops = {modem_link_open, tcp_open, ws_open, send_text,
                                    ws_close, tcp_close, modem_link_close};
    int valid = session_validate(CONFIG_BADGE_WS_HOST, CONFIG_BADGE_WS_PORT,
                                CONFIG_BADGE_WS_PATH, CONFIG_BADGE_WS_TEXT,
                                CONFIG_BADGE_WS_EXTRA_HEADER);
    if (valid < 0) {
        LOG_ERR("WS配置无效: %d", valid);
        return valid;
    }
    LOG_INF("启动PPP与WebSocket单次文本发送");
    int result = session_run(&ops, NULL, CONFIG_BADGE_WS_TEXT);
    if (result == 0) {
        if (modem_close_error()) {
            LOG_ERR("固定文本已完整发送，但关机异常 (%d)，请检查保护日志", modem_close_error());
            return modem_close_error();
        }
        LOG_INF("固定文本已完整发送，会话结束；服务端接收需单独核验");
    } else {
        LOG_ERR("会话失败: %d；不自动重拨，请检查对应阶段日志", result);
    }
    return result;
}
