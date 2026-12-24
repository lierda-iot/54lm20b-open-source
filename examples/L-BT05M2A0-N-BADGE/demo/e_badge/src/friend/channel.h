#pragma once
#include <stdbool.h>
#include <stdint.h>

struct bt_conn;
/* Single friend link, ATT MTU 23. Send and lifecycle calls run on the main thread. */
#define FRIEND_FRAME_MAX 20
#define FRIEND_TEST_BYTES 10
enum friend_pipe {
    FRIEND_PIPE_DATA,   /* central writes FE61, peripheral replies on FE62 */
    FRIEND_PIPE_DUPLEX, /* both directions on FE63 */
};

enum friend_tx_state { TX_WAIT, TX_READY, TX_BUSY, TX_SENT, TX_FAILED, TX_UNAVAILABLE };
struct friend_frames {
    enum friend_tx_state state;
    uint8_t rx_len, tx_len;
    uint8_t rx[FRIEND_FRAME_MAX], tx[FRIEND_FRAME_MAX];
};

void friend_channel_start(struct bt_conn *conn, bool central);
void friend_channel_poll(void);
void friend_channel_snapshot(struct friend_frames *frames);
void friend_channel_stop(void);
int friend_channel_send(enum friend_pipe pipe, const void *data, uint16_t len);
