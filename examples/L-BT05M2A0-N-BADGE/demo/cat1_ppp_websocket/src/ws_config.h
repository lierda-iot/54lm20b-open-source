#ifndef BADGE_WS_CONFIG_H
#define BADGE_WS_CONFIG_H

/* Zephyr v4.4.0 的 WebSocket 握手通过 PSA 计算 SHA-1。 */
#if defined(CONFIG_WEBSOCKET_CLIENT) && !defined(CONFIG_PSA_WANT_ALG_SHA_1)
#error WebSocket_client_requires_PSA_SHA_1
#endif

#endif
