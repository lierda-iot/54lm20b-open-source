#ifndef BADGE_WS_SESSION_H
#define BADGE_WS_SESSION_H

#include <stddef.h>
#include <stdbool.h>

/* 仅在硬件与网络边界注入操作，主机测试运行相同的会话代码。 */
struct session_ops {
    int (*link_open)(void *ctx);
    int (*tcp_open)(void *ctx);
    int (*ws_open)(void *ctx, int tcp);
    int (*send_text)(void *ctx, int ws, const char *text, size_t length);
    void (*ws_close)(void *ctx, int ws, int tcp);
    void (*tcp_close)(void *ctx, int tcp);
    void (*link_close)(void *ctx);
    /* 仅完整发送后调用，成功则把链路交给信号监测，失败仍由会话清理。 */
    int (*start_monitor)(void *ctx);
};

int session_run(const struct session_ops *ops, void *ctx, const char *text);
int session_uart_handoff_result(int disable_result, bool rx_disabled);
int session_validate(const char *host, unsigned port, const char *path,
                     const char *text, const char *header);
struct session_power_ops {
    int (*enable)(void *ctx);
    void (*wait_ms)(void *ctx, unsigned milliseconds);
};
int session_power_start(const struct session_power_ops *ops, void *ctx, unsigned settle_ms);
int session_probe_baud(int (*probe)(void *ctx, unsigned rate), void *ctx,
                       unsigned current, const unsigned *rates, size_t count);
int session_cereg_status(const char *response);
bool session_cell_registered(int status);
int session_sim_status(const char *response);
int session_iccid(const char *response, char *out, size_t capacity);
int session_csq(const char *response, char *out, size_t capacity);
bool session_at_has_cme_error(const char *response);

#endif
