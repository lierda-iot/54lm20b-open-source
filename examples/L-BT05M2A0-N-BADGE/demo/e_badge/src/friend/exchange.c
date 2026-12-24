#include "exchange.h"
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <string.h>

LOG_MODULE_REGISTER(badge_exchange, LOG_LEVEL_INF);

#define FRIEND_UUID(n) BT_UUID_DECLARE_128(BT_UUID_128_ENCODE((0x81850000 + (n)), 0x6384, \
                                                              0x4059, 0x9252, 0xa92824d31837))
#define FRIEND_SERVICE FRIEND_UUID(1)
#define FRIEND_DATA FRIEND_UUID(2)
static const struct bt_uuid *const profile_uuid = FRIEND_DATA;

/* The application owns the connection reference. Only the admitted peripheral
 * session can serve a read/write. The RX thread never touches LVGL. */
static struct k_spinlock guard;
static struct {
    struct bt_conn *conn;
    const uint8_t *local;
    uint8_t expected[FRIEND_PROFILE_LEN];
    enum { IDLE, SERVE_READ, SERVE_WRITE, DISCOVER, READ, WRITE, WAIT, DONE, FAILED } step;
    uint16_t handle;
} session;

static ssize_t serve_read(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                          void *buf, uint16_t len, uint16_t offset)
{
    const uint8_t *local = NULL;
    K_SPINLOCK(&guard) {
        if (session.conn == conn && (session.step == SERVE_READ || session.step == SERVE_WRITE)
            && !offset) {
            local = session.local;
            session.step = SERVE_WRITE;
        }
    }
    if (!local) return BT_GATT_ERR(BT_ATT_ERR_READ_NOT_PERMITTED);
    return bt_gatt_attr_read(conn, attr, buf, len, offset, local, FRIEND_PROFILE_LEN);
}

static ssize_t serve_write(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                           const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
    if (offset || len != FRIEND_PROFILE_LEN || flags) {
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
    }
    int result = BT_GATT_ERR(BT_ATT_ERR_WRITE_NOT_PERMITTED);
    K_SPINLOCK(&guard) {
        if (session.conn == conn && session.step == SERVE_WRITE) {
            if (!memcmp(buf, session.expected, len)) {
                session.step = DONE;
                result = len;
            } else {
                session.step = FAILED;
            }
        }
    }
    return result;
}

BT_GATT_SERVICE_DEFINE(friend_service,
    BT_GATT_PRIMARY_SERVICE(FRIEND_SERVICE),
    BT_GATT_CHARACTERISTIC(FRIEND_DATA, BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE,
                           BT_GATT_PERM_READ | BT_GATT_PERM_WRITE, serve_read, serve_write, NULL));

static uint8_t discovered(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                          struct bt_gatt_discover_params *params)
{
    const struct bt_gatt_chrc *chrc = attr ? attr->user_data : NULL;
    if (!chrc) LOG_WRN("Profile characteristic not found");
    K_SPINLOCK(&guard) {
        if (session.conn == conn && session.step == WAIT) {
            session.handle = chrc ? chrc->value_handle : 0;
            session.step = session.handle ? READ : FAILED;
        }
    }
    return BT_GATT_ITER_STOP;
}

static uint8_t received(struct bt_conn *conn, uint8_t err, struct bt_gatt_read_params *params,
                        const void *data, uint16_t len)
{
    if (err || !data || len != FRIEND_PROFILE_LEN)
        LOG_WRN("Profile read: ATT 0x%02x, length %u", err, len);
    K_SPINLOCK(&guard) {
        if (session.conn == conn && session.step == WAIT) {
            bool valid = !err && data && len == FRIEND_PROFILE_LEN &&
                         !memcmp(data, session.expected, len);
            session.step = valid ? WRITE : FAILED;
        }
    }
    return BT_GATT_ITER_STOP;
}

static void written(struct bt_conn *conn, uint8_t err, struct bt_gatt_write_params *params)
{
    if (err) LOG_WRN("Profile write: ATT 0x%02x", err);
    K_SPINLOCK(&guard) {
        if (session.conn == conn && session.step == WAIT) session.step = err ? FAILED : DONE;
    }
}

void exchange_start(struct bt_conn *conn, bool central, const uint8_t *local,
                    const struct friend_peer *peer)
{
    K_SPINLOCK(&guard) {
        session.conn = conn;
        session.local = local;
        memcpy(session.expected, peer->mac, 6);
        memcpy(session.expected + 6, peer->name, FRIEND_NAME_LEN);
        session.step = central ? DISCOVER : SERVE_READ;
    }
}

void exchange_stop(void)
{
    K_SPINLOCK(&guard) {
        session.conn = NULL;
        session.step = IDLE;
    }
}

enum exchange_state exchange_poll(struct bt_conn *conn)
{
    static struct bt_gatt_discover_params discover;
    static struct bt_gatt_read_params read;
    static struct bt_gatt_write_params write;
    int step;
    K_SPINLOCK(&guard) {
        step = session.step;
        if (step == DISCOVER || step == READ || step == WRITE) session.step = WAIT;
    }
    int err;
    switch (step) {
    case DISCOVER:
        discover = (struct bt_gatt_discover_params){
            .uuid = profile_uuid, .func = discovered, .type = BT_GATT_DISCOVER_CHARACTERISTIC,
            .start_handle = BT_ATT_FIRST_ATTRIBUTE_HANDLE, .end_handle = BT_ATT_LAST_ATTRIBUTE_HANDLE,
        };
        err = bt_gatt_discover(conn, &discover);
        break;
    case READ:
        read = (struct bt_gatt_read_params){
            .func = received, .handle_count = 1, .single.handle = session.handle,
        };
        err = bt_gatt_read(conn, &read);
        break;
    case WRITE:
        write = (struct bt_gatt_write_params){
            .func = written, .handle = session.handle, .data = session.local, .length = FRIEND_PROFILE_LEN,
        };
        err = bt_gatt_write(conn, &write);
        break;
    case DONE:
        return EXCHANGE_DONE;
    case FAILED:
        return EXCHANGE_FAILED;
    default:
        return EXCHANGE_BUSY;
    }
    if (err == -ENOMEM || err == -EAGAIN) {
        K_SPINLOCK(&guard) {
            if (session.conn == conn && session.step == WAIT) session.step = step;
        }
        return EXCHANGE_BUSY;
    }
    if (err) LOG_WRN("Profile request step %d: %d", step, err);
    return err ? EXCHANGE_FAILED : EXCHANGE_BUSY;
}
