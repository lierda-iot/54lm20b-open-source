#include "session.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>

static int cereg_number(const char **cursor, int maximum)
{
    const char *start = *cursor + strspn(*cursor, " \t");
    if (*start < '0' || *start > '9') {
        return -EPROTO;
    }
    char *end;
    long result = strtol(start, &end, 10);
    *cursor = end + strspn(end, " \t");
    return result <= maximum ? (int)result : -EPROTO;
}

int session_cereg_status(const char *response)
{
    for (const char *line = response; line != NULL;) {
        if (strncmp(line, "+CEREG:", 7) == 0) {
            const char *field = line + 7;
            if (cereg_number(&field, 5) >= 0 && *field == ',') {
                field++;
                int status = cereg_number(&field, 255);
                if (status >= 0 && (*field == '\r' || *field == '\n' ||
                                    *field == ',' || *field == '\0')) {
                    return status;
                }
            }
        }
        const char *newline = strchr(line, '\n');
        line = newline == NULL ? NULL : newline + 1;
    }
    return -EPROTO;
}

bool session_cell_registered(int status)
{
    return status == 1 || status == 5;
}

static const char *at_line(const char *response, const char *prefix)
{
    size_t length = strlen(prefix);
    for (const char *line = response; line != NULL;) {
        if (strncmp(line, prefix, length) == 0 && strstr(line, "\r\n") != NULL) {
            return line + length;
        }
        const char *newline = strchr(line, '\n');
        line = newline == NULL ? NULL : newline + 1;
    }
    return NULL;
}

bool session_at_has_cme_error(const char *response)
{
    return at_line(response, "+CME ERROR:") != NULL;
}

int session_sim_status(const char *response)
{
    const char *field = at_line(response, "+CME ERROR:");
    if (field != NULL) {
        int status = cereg_number(&field, 65535);
        if (strncmp(field, "\r\n", 2) == 0) {
            switch (status) {
            case 10: return -ENODEV;
            case 11:
            case 12: return -EACCES;
            case 14: return -EAGAIN;
            default: break;
            }
        }
        return -EIO;
    }
    field = at_line(response, "+CPIN:");
    if (field == NULL) {
        return -EIO;
    }
    field += strspn(field, " \t");
    if (strncmp(field, "READY\r\n", 7) == 0) {
        return 0;
    }
    if (strncmp(field, "SIM PIN\r\n", 9) == 0 ||
        strncmp(field, "SIM PUK\r\n", 9) == 0) {
        return -EACCES;
    }
    return -EIO;
}

int session_probe_baud(int (*probe)(void *ctx, unsigned rate), void *ctx,
                       unsigned current, const unsigned *rates, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        if (rates[i] == current) {
            continue;
        }
        int err = probe(ctx, rates[i]);
        if (err != -ETIMEDOUT) {
            return err;
        }
    }
    return -ETIMEDOUT;
}

int session_power_start(const struct session_power_ops *ops, void *ctx, unsigned settle_ms)
{
    if (!ops || !ops->enable || !ops->wait_ms) { return -EINVAL; }
    int result = ops->enable(ctx);
    if (result < 0) { return result; }
    ops->wait_ms(ctx, settle_ms);
    return 0;
}

int session_validate(const char *host, unsigned port, const char *path,
                     const char *text, const char *header)
{
    if (!host || !path || !text || !header || !host[0] || path[0] != '/' ||
        !text[0] || port == 0 || port > 65535) { return -EINVAL; }
    size_t host_len = strlen(host), path_len = strlen(path), header_len = strlen(header);
    if (host_len > 240 || path_len > 512 || strlen(text) > 256 || header_len > 512) {
        return -EMSGSIZE;
    }
    for (size_t i = 0; i < host_len; ++i) {
        char c = host[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '.' || c == '-')) { return -EINVAL; }
    }
    for (size_t i = 0; i < path_len; ++i) {
        unsigned char c = (unsigned char)path[i];
        if (c <= 32 || c >= 127 || c == '#') { return -EINVAL; }
    }
    if (header_len && (header_len < 2 || strcmp(header + header_len - 2, "\r\n"))) {
        return -EINVAL;
    }
    return 0;
}

int session_uart_handoff_result(int disable_result, bool rx_disabled)
{
    if (disable_result == -EFAULT) { return 0; }
    if (disable_result < 0) { return disable_result; }
    return rx_disabled ? 0 : -ETIMEDOUT;
}

int session_run(const struct session_ops *ops, void *ctx, const char *text)
{
    if (ops == NULL || text == NULL || text[0] == '\0' ||
        ops->link_open == NULL || ops->tcp_open == NULL || ops->ws_open == NULL ||
        ops->send_text == NULL || ops->ws_close == NULL ||
        ops->tcp_close == NULL || ops->link_close == NULL) { return -EINVAL; }
    int tcp = -1, ws = -1;
    int result = ops->link_open(ctx);
    if (result < 0) { goto out; }
    tcp = ops->tcp_open(ctx);
    if (tcp < 0) { result = tcp; goto out; }
    ws = ops->ws_open(ctx, tcp);
    if (ws < 0) { result = ws; goto out; }
    size_t length = strlen(text);
    result = ops->send_text(ctx, ws, text, length);
    if (result >= 0) { result = (size_t)result == length ? 0 : -EIO; }
out:
    if (ws >= 0) { ops->ws_close(ctx, ws, tcp); }
    if (tcp >= 0) { ops->tcp_close(ctx, tcp); }
    ops->link_close(ctx);
    return result;
}
