#pragma once
#include <zephyr/bluetooth/conn.h>
#include "proximity.h"

enum exchange_state { EXCHANGE_BUSY, EXCHANGE_DONE, EXCHANGE_FAILED };

void exchange_start(struct bt_conn *conn, bool central, const uint8_t *local,
                    const struct friend_peer *peer);
enum exchange_state exchange_poll(struct bt_conn *conn);
void exchange_stop(void);
