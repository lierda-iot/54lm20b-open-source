#include "channel.h"
#include <errno.h>
#include <string.h>
#include <ncs_version.h>
#include <zephyr/version.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(badge_channel, LOG_LEVEL_INF);

#define SERVICE_UUID BT_UUID_DECLARE_16(0xfe60)
#define RX_UUID      BT_UUID_DECLARE_16(0xfe61)
#define TX_UUID      BT_UUID_DECLARE_16(0xfe62)
#define DUPLEX_UUID  BT_UUID_DECLARE_16(0xfe63)
#define WRITES (BT_GATT_CHRC_WRITE | BT_GATT_CHRC_WRITE_WITHOUT_RESP)
#define CCC_PERMS (BT_GATT_PERM_READ | BT_GATT_PERM_WRITE)
static const struct bt_uuid *const service_uuid = SERVICE_UUID;

/* The connection reference belongs to connection.c. Stop before releasing it.
 * Bluetooth callbacks only publish results. The main thread starts ATT requests. */
enum phase { OFF, SERVICE, ATTRIBUTES, SUB_TX, SUB_DUPLEX, WAITING, READY, UNAVAILABLE };
static struct k_spinlock lock;
static struct {
    struct bt_conn *conn;
    struct friend_frames frames;
    enum phase phase;
    bool central;
    uint16_t first, last, rx, tx, duplex, tx_ccc, duplex_ccc;
    uint16_t preceding;
} link;

static ssize_t read_info(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                         void *buf, uint16_t len, uint16_t offset)
{
    const char *value = attr->user_data;
    return bt_gatt_attr_read(conn, attr, buf, len, offset, value, strlen(value));
}

#define INFO(uuid, value) BT_GATT_CHARACTERISTIC(uuid, BT_GATT_CHRC_READ, BT_GATT_PERM_READ, \
                                                 read_info, NULL, value)

/* Match the reference device's unusual 2A27 placement. NCS 3.4.3 orders
 * static attribute blocks by name: _1_gatt_svc, this block, _2_gap_svc.
 * No duplicate 1801 declaration. Check the linked table on SDK upgrades. */
BT_GATT_SERVICE_DEFINE(_1_gatt_svc_hw,
    INFO(BT_UUID_DIS_HARDWARE_REVISION, CONFIG_SOC));

BT_GATT_SERVICE_DEFINE(badge_info,
    BT_GATT_PRIMARY_SERVICE(BT_UUID_DIS),
    INFO(BT_UUID_DIS_MODEL_NUMBER, "L-BT05M2A0-N-BADGE"),
    INFO(BT_UUID_DIS_FIRMWARE_REVISION, "NCS " NCS_VERSION_STRING),
    INFO(BT_UUID_DIS_SOFTWARE_REVISION, "Zephyr " KERNEL_VERSION_STRING));

/* Copy from the RX thread before the stack releases the ATT buffer. */
static bool store_frame(struct bt_conn *conn, bool central, const void *data, uint16_t len)
{
    bool accepted = false;
    K_SPINLOCK(&lock) {
        if (link.conn == conn && link.central == central) {
            memcpy(link.frames.rx, data, len);
            link.frames.rx_len = len;
            accepted = true;
        }
    }
    return accepted;
}

static ssize_t on_write(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                        const void *data, uint16_t len, uint16_t offset, uint8_t flags)
{
    if (offset) return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
    if (!len || len > FRIEND_FRAME_MAX || (flags & ~BT_GATT_WRITE_FLAG_CMD))
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
    if (!store_frame(conn, false, data, len)) return BT_GATT_ERR(BT_ATT_ERR_WRITE_NOT_PERMITTED);
    LOG_INF("Friend RX 0x%04x (%u bytes)", BT_UUID_16(attr->uuid)->val, len);
    return len;
}

/* Value indices in the local table only. Remote handles are discovered. */
enum { TX_VALUE = 4, DUPLEX_VALUE = 7 };
BT_GATT_SERVICE_DEFINE(badge_channel,
    BT_GATT_PRIMARY_SERVICE(SERVICE_UUID),
    BT_GATT_CHARACTERISTIC(RX_UUID, WRITES, BT_GATT_PERM_WRITE, NULL, on_write, NULL),
    BT_GATT_CHARACTERISTIC(TX_UUID, BT_GATT_CHRC_NOTIFY | BT_GATT_CHRC_INDICATE,
                           BT_GATT_PERM_NONE, NULL, NULL, NULL),
    BT_GATT_CCC(NULL, CCC_PERMS),
    BT_GATT_CHARACTERISTIC(DUPLEX_UUID, WRITES | BT_GATT_CHRC_NOTIFY,
                           BT_GATT_PERM_WRITE, NULL, on_write, NULL),
    BT_GATT_CCC(NULL, CCC_PERMS));

static uint8_t discovered(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                          struct bt_gatt_discover_params *params)
{
    uint8_t result = BT_GATT_ITER_STOP;
    K_SPINLOCK(&lock) {
        if (link.conn != conn || link.phase != WAITING) K_SPINLOCK_BREAK;
        if (params->type == BT_GATT_DISCOVER_PRIMARY) {
            const struct bt_gatt_service_val *svc = attr ? attr->user_data : NULL;
            if (!svc || attr->handle >= svc->end_handle) {
                link.phase = UNAVAILABLE;
            } else {
                link.first = attr->handle + 1;
                link.last = svc->end_handle;
                link.phase = ATTRIBUTES;
            }
        } else if (!attr) {
            link.phase = link.rx && link.tx && link.tx_ccc
                         ? SUB_TX : UNAVAILABLE;
        } else {
            /* Find Information returns the value UUID and both CCC descriptors.
             * Bind a CCC only to the characteristic it follows. */
            if (!bt_uuid_cmp(attr->uuid, BT_UUID_GATT_CHRC)) link.preceding = 0;
            else if (!bt_uuid_cmp(attr->uuid, RX_UUID)) link.rx = attr->handle;
            else if (!bt_uuid_cmp(attr->uuid, TX_UUID)) link.preceding = link.tx = attr->handle;
            else if (!bt_uuid_cmp(attr->uuid, DUPLEX_UUID))
                link.preceding = link.duplex = attr->handle;
            else if (!bt_uuid_cmp(attr->uuid, BT_UUID_GATT_CCC) && link.preceding) {
                if (link.preceding == link.tx) link.tx_ccc = attr->handle;
                if (link.preceding == link.duplex) link.duplex_ccc = attr->handle;
            }
            result = BT_GATT_ITER_CONTINUE;
        }
    }
    return result;
}

static struct bt_gatt_subscribe_params tx_sub, duplex_sub;

static uint8_t notified(struct bt_conn *conn, struct bt_gatt_subscribe_params *sub,
                        const void *data, uint16_t len)
{
    if (!data) return BT_GATT_ITER_STOP;
    if (len && len <= FRIEND_FRAME_MAX && store_frame(conn, true, data, len))
        LOG_INF("Friend RX %s (%u bytes)", sub == &tx_sub ? "FE62" : "FE63", len);
    return BT_GATT_ITER_CONTINUE;
}

static void subscribed(struct bt_conn *conn, uint8_t err, struct bt_gatt_subscribe_params *sub)
{
    K_SPINLOCK(&lock) {
        if (link.conn == conn && link.phase == WAITING) {
            if (sub == &tx_sub && err) link.phase = UNAVAILABLE;
            else if (sub == &tx_sub && link.duplex && link.duplex_ccc) link.phase = SUB_DUPLEX;
            else link.phase = READY;
        }
    }
}

void friend_channel_start(struct bt_conn *conn, bool central)
{
    K_SPINLOCK(&lock) {
        link.conn = conn;
        link.frames = (struct friend_frames){0};
        link.central = central;
        link.phase = central ? SERVICE : READY;
    }
}

void friend_channel_stop(void)
{
    /* Volatile subscriptions are removed by Zephyr on disconnect. */
    K_SPINLOCK(&lock) {
        memset(&link, 0, sizeof(link));
    }
}

void friend_channel_poll(void)
{
    static struct bt_gatt_discover_params discover;
    enum phase next;
    K_SPINLOCK(&lock) {
        next = link.phase;
        if (next == UNAVAILABLE) link.phase = OFF;
        else if (next >= SERVICE && next <= SUB_DUPLEX) link.phase = WAITING;
    }
    int err;
    if (next == SERVICE || next == ATTRIBUTES) {
        discover = (struct bt_gatt_discover_params){
            .func = discovered, .uuid = next == SERVICE ? service_uuid : NULL,
            .type = next == SERVICE ? BT_GATT_DISCOVER_PRIMARY : BT_GATT_DISCOVER_ATTRIBUTE,
            .start_handle = next == SERVICE ? BT_ATT_FIRST_ATTRIBUTE_HANDLE : link.first,
            .end_handle = next == SERVICE ? BT_ATT_LAST_ATTRIBUTE_HANDLE : link.last,
        };
        err = bt_gatt_discover(link.conn, &discover);
    } else if (next == SUB_TX || next == SUB_DUPLEX) {
        struct bt_gatt_subscribe_params *sub = next == SUB_TX ? &tx_sub : &duplex_sub;
        *sub = (struct bt_gatt_subscribe_params){
            .notify = notified, .subscribe = subscribed, .value = BT_GATT_CCC_NOTIFY,
            .value_handle = next == SUB_TX ? link.tx : link.duplex,
            .ccc_handle = next == SUB_TX ? link.tx_ccc : link.duplex_ccc,
        };
        atomic_set_bit(sub->flags, BT_GATT_SUBSCRIBE_FLAG_VOLATILE);
        err = bt_gatt_subscribe(link.conn, sub);
    } else {
        if (next == UNAVAILABLE) LOG_WRN("Peer FE60 unavailable, keeping friend link");
        return;
    }
    if (err) {
        K_SPINLOCK(&lock) {
            link.phase = err == -ENOMEM ? next : (next == SUB_DUPLEX ? READY : UNAVAILABLE);
        }
    }
}

static bool notify_enabled(void)
{
    return bt_gatt_is_subscribed(link.conn, &badge_channel.attrs[TX_VALUE], BT_GATT_CCC_NOTIFY);
}

void friend_channel_snapshot(struct friend_frames *frames)
{
    enum phase phase;
    K_SPINLOCK(&lock) {
        phase = link.phase;
        *frames = link.frames;
    }
    if (phase == UNAVAILABLE || phase == OFF) frames->state = TX_UNAVAILABLE;
    else if (phase != READY || (!link.central && !notify_enabled())) frames->state = TX_WAIT;
    else if (frames->state == TX_WAIT) frames->state = TX_READY;
}

static void write_complete(struct bt_conn *conn, uint8_t err, struct bt_gatt_write_params *params)
{
    K_SPINLOCK(&lock) {
        if (link.conn == conn && link.frames.state == TX_BUSY)
            link.frames.state = err ? TX_FAILED : TX_SENT;
    }
    if (err) LOG_WRN("FE61 write failed: %u", err);
}

int friend_channel_send(enum friend_pipe pipe, const void *data, uint16_t len)
{
    if (pipe != FRIEND_PIPE_DATA && pipe != FRIEND_PIPE_DUPLEX) return -EINVAL;
    if (!data || !len || len > FRIEND_FRAME_MAX) return -EMSGSIZE;
    if (!link.conn) return -ENOTCONN;
    struct friend_frames view;
    friend_channel_snapshot(&view);
    if (view.state == TX_UNAVAILABLE) return -ENOTSUP;
    if (view.state == TX_BUSY) return -EBUSY;
    if (view.state == TX_WAIT) return -EAGAIN;
    if (pipe == FRIEND_PIPE_DUPLEX) {
        if (link.central)
            return link.duplex ? bt_gatt_write_without_response(link.conn, link.duplex, data,
                                                                  len, false) : -ENOTSUP;
        const struct bt_gatt_attr *attr = &badge_channel.attrs[DUPLEX_VALUE];
        if (!bt_gatt_is_subscribed(link.conn, attr, BT_GATT_CCC_NOTIFY)) return -EAGAIN;
        return bt_gatt_notify(link.conn, attr, data, len);
    }

    /* FE61 is a Write Request. Keep the payload until its response arrives. */
    static struct bt_gatt_write_params write;
    K_SPINLOCK(&lock) {
        memcpy(link.frames.tx, data, len);
        link.frames.tx_len = len;
        link.frames.state = TX_BUSY;
    }
    int err;
    if (link.central) {
        write = (struct bt_gatt_write_params){
            .handle = link.rx, .data = link.frames.tx, .length = len, .func = write_complete,
        };
        err = bt_gatt_write(link.conn, &write);
    } else {
        err = bt_gatt_notify(link.conn, &badge_channel.attrs[TX_VALUE], data, len);
    }
    if (err || !link.central) {
        K_SPINLOCK(&lock) {
            link.frames.state = err ? TX_FAILED : TX_SENT;
        }
    }
    return err;
}
