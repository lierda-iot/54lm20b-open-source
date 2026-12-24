#pragma once
#include "proximity.h"
#include "channel.h"

enum friend_stage {
    FRIEND_SEARCH, FRIEND_FOUND, FRIEND_CLOSER, FRIEND_CONNECTING,
    FRIEND_EXCHANGING, FRIEND_SUCCESS, FRIEND_CLIENT, FRIEND_RADIO_ERROR
};

static inline bool friend_has_channel(enum friend_stage stage)
{
    return stage == FRIEND_SUCCESS || stage == FRIEND_CLIENT;
}

struct friend_view {
    enum friend_stage stage;
    int8_t rssi;
    char name[FRIEND_NAME_LEN + 1];
    char address[18];
    struct friend_frames frames;
};

void friend_open(void);
void friend_close(void);
void friend_send_random(void);
const struct friend_view *friend_poll(uint32_t now);
