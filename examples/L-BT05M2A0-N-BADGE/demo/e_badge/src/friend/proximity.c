#include "proximity.h"
#include <string.h>

enum { WINDOW_MS = 1000, LOST_MS = 1500, NAME_MS = 2000, MARGIN_DB = 6 };
static const char prefix[] = "E_BADGE_";

void friend_profile(uint8_t out[FRIEND_PROFILE_LEN], const uint8_t mac[6])
{
    static const char hex[] = "0123456789ABCDEF";
    memcpy(out, mac, 6);
    memcpy(out + 6, prefix, sizeof(prefix) - 1);
    for (int i = 0; i < 3; ++i) {
        out[14 + 2*i] = hex[mac[3+i] >> 4];
        out[15 + 2*i] = hex[mac[3+i] & 15];
    }
}

/* Both badges compare the full identity in display order, even if their names match. */
bool friend_initiator(const uint8_t local[6], uint8_t type, const struct friend_peer *peer)
{
    int order = memcmp(local, peer->mac, 6);
    return order < 0 || (order == 0 && type < peer->type);
}

/* Parse complete AD elements. A scan response may precede its ADV_IND. */
static bool parse(const uint8_t *data, size_t len, bool response, char *name)
{
    bool first = false, second = false;
    while (len) {
        size_t size = *data++;
        --len;
        if (!size) break;
        if (size > len) return false;
        if (*data == 0x03 || *data == 0x02) {
            if (!(size & 1)) return false;
            for (size_t i = 1; i < size; i += 2) {
                uint16_t uuid = data[i] | ((uint16_t)data[i+1] << 8);
                first |= uuid == 0x60fe;
                second |= uuid == 0xba0e;
            }
        } else if (*data == 0x09) {
            if (size < 2 || size > FRIEND_NAME_LEN + 1 || memchr(data + 1, 0, size - 1)) return false;
            memcpy(name, data + 1, size - 1);
            name[size - 1] = 0;
            if (!strstr(name, "E_BADGE")) return false;
        }
        data += size;
        len -= size;
    }
    return response ? name[0] != 0 : first && second;
}

static void sample(struct friend_peer *peer, int8_t rssi, uint32_t now, int threshold)
{
    peer->samples[peer->next] = rssi;
    peer->sampled[peer->next] = now;
    peer->next = (peer->next + 1) % 5;
    if (peer->count < 5) ++peer->count;
    peer->last_seen = now;
    if (peer->count < 5 || now - peer->sampled[peer->next] > WINDOW_MS) {
        /* Show the latest reading until a full RSSI window is available. */
        peer->median = rssi;
        peer->hits = peer->misses = 0;
        peer->near = false;
        return;
    }
    int8_t sorted[5];
    for (int i = 0; i < 5; ++i) {
        int j = i;
        while (j && sorted[j-1] > peer->samples[i]) {
            sorted[j] = sorted[j-1];
            --j;
        }
        sorted[j] = peer->samples[i];
    }
    peer->median = sorted[2];
    if (peer->median >= threshold) {
        peer->misses = 0;
        if (peer->hits < 3) ++peer->hits;
        if (peer->hits == 3) peer->near = true;
    } else if (peer->median < threshold - MARGIN_DB) {
        peer->hits = 0;
        if (peer->misses < 3) ++peer->misses;
        if (peer->misses == 3) peer->near = false;
    } else {
        peer->hits = peer->misses = 0;
    }
}

void friend_report(struct friend_peer *peers, const uint8_t mac[6], uint8_t type,
                   const uint8_t *data, size_t len, bool response, int8_t rssi,
                   uint32_t now, int threshold)
{
    char name[FRIEND_NAME_LEN + 1] = {0};
    bool match = parse(data, len, response, name);
    struct friend_peer *peer = NULL, *free_slot = NULL;
    for (int i = 0; i < FRIEND_MAX_PEERS; ++i) {
        struct friend_peer *p = &peers[i];
        if ((p->count && now - p->last_seen >= LOST_MS) ||
            (!p->count && p->name[0] && now - p->named >= NAME_MS)) {
            memset(p, 0, sizeof(*p));
        }
        if (!p->count && !p->name[0]) {
            if (!free_slot) free_slot = p;
        } else if (p->type == type && !memcmp(p->mac, mac, 6)) {
            peer = p;
            break;
        }
    }
    if (!match) {
        if (peer) memset(peer, 0, sizeof(*peer));
        return;
    }
    if (!peer) {
        if (!free_slot) return;
        peer = free_slot;
        memcpy(peer->mac, mac, 6);
        peer->type = type;
    }
    if (name[0]) {
        memcpy(peer->name, name, sizeof(peer->name));
        peer->named = now;
    }
    if (!response && rssi >= -127 && rssi <= 20) {
        sample(peer, rssi, now, threshold);
    }
}

static bool fresh(const struct friend_peer *peer, uint32_t now)
{
    return peer->count && peer->name[0] && now - peer->last_seen < LOST_MS &&
           now - peer->named < NAME_MS;
}

int friend_discovered(const struct friend_peer *peers, uint32_t now)
{
    int best = FRIEND_NONE;
    for (int i = 0; i < FRIEND_MAX_PEERS; ++i) {
        if (fresh(&peers[i], now) && (best < 0 || peers[i].median > peers[best].median))
            best = i;
    }
    return best;
}

int friend_select(const struct friend_peer *peers, uint32_t now)
{
    int best = FRIEND_NONE, runner_up = -200;
    for (int i = 0; i < FRIEND_MAX_PEERS; ++i) {
        const struct friend_peer *p = &peers[i];
        if (!p->near || !fresh(p, now)) continue;
        if (best < 0 || p->median > peers[best].median) {
            if (best >= 0) runner_up = peers[best].median;
            best = i;
        } else if (p->median > runner_up) {
            runner_up = p->median;
        }
    }
    if (best >= 0 && peers[best].median - runner_up < MARGIN_DB) return FRIEND_AMBIGUOUS;
    return best;
}

int friend_incoming(const struct friend_peer *peers, const uint8_t mac[6], uint8_t type,
                    uint32_t now)
{
    int selected = friend_select(peers, now);
    if (selected == FRIEND_AMBIGUOUS) return FRIEND_AMBIGUOUS;
    for (int i = 0; i < FRIEND_MAX_PEERS; ++i) {
        const struct friend_peer *p = &peers[i];
        if (p->type != type || memcmp(p->mac, mac, 6)) continue;
        if (selected >= 0 && selected != i) return FRIEND_AMBIGUOUS;
        /* A recent matching ADV_IND and name identify the peer. The initiator
         * already applied its own RSSI filter before sending CONNECT_IND. */
        if (fresh(p, now)) return i;
    }
    return selected >= 0 ? FRIEND_AMBIGUOUS : FRIEND_NONE;
}
