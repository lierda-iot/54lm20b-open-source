#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FRIEND_NAME_LEN 14
#define FRIEND_PROFILE_LEN (6 + FRIEND_NAME_LEN)
#define FRIEND_MAX_PEERS 8
#define FRIEND_AMBIGUOUS (-2)
#define FRIEND_NONE (-1)

struct friend_peer {
    uint8_t mac[6]; /* Display order, most significant octet first. */
    uint8_t type;
    char name[FRIEND_NAME_LEN + 1];
    int8_t samples[5], median;
    uint8_t count, next, hits, misses;
    uint32_t last_seen, named, sampled[5];
    bool near;
};

void friend_profile(uint8_t out[FRIEND_PROFILE_LEN], const uint8_t mac[6]);
bool friend_initiator(const uint8_t local[6], uint8_t type, const struct friend_peer *peer);
void friend_report(struct friend_peer *peers, const uint8_t mac[6], uint8_t type,
                   const uint8_t *data, size_t len, bool response, int8_t rssi,
                   uint32_t now, int threshold);
/* Only friend_select authorizes initiation. A peripheral may still be
 * collecting RSSI samples when the selected central connects. */
int friend_discovered(const struct friend_peer *peers, uint32_t now);
int friend_select(const struct friend_peer *peers, uint32_t now);
int friend_incoming(const struct friend_peer *peers, const uint8_t mac[6], uint8_t type,
                    uint32_t now);
