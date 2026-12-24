#include "connection.h"
#include "channel.h"
#include "exchange.h"
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/random/random.h>
#include <zephyr/sys/byteorder.h>
#include <string.h>

LOG_MODULE_REGISTER(badge_friend, LOG_LEVEL_INF);

static const struct bt_data ad[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
    BT_DATA_BYTES(BT_DATA_UUID16_ALL, BT_UUID_16_ENCODE(0x60fe), BT_UUID_16_ENCODE(0xba0e)),
};
static const struct bt_le_adv_param adv_params =
    BT_LE_ADV_PARAM_INIT(BT_LE_ADV_OPT_CONN | BT_LE_ADV_OPT_USE_IDENTITY, 160, 160, NULL);
static const struct bt_le_scan_param scan_params =
    BT_LE_SCAN_PARAM_INIT(BT_LE_SCAN_TYPE_ACTIVE, BT_LE_SCAN_OPT_NONE, 96, 64);
static const struct bt_conn_le_create_param create_params = {
    .interval = 96, .window = 64, .timeout = 300, /* 3 s */
};
/* Match the peripheral's automatic parameter update after connection.
 * The scan threshold and initiation timeout do not govern an active link. */
static const struct bt_le_conn_param link_params =
    BT_LE_CONN_PARAM_INIT(CONFIG_BT_PERIPHERAL_PREF_MIN_INT, CONFIG_BT_PERIPHERAL_PREF_MAX_INT,
                          CONFIG_BT_PERIPHERAL_PREF_LATENCY, CONFIG_BT_PERIPHERAL_PREF_TIMEOUT);
static uint8_t profile[FRIEND_PROFILE_LEN + 1];
static const struct bt_data sd[] = {
    BT_DATA(BT_DATA_NAME_COMPLETE, profile + 6, FRIEND_NAME_LEN),
};
static bt_addr_le_t identity;
static struct friend_peer peers[FRIEND_MAX_PEERS];
static struct k_spinlock scan_lock;
static bool collecting;

/* A retained reference prevents object reuse until this thread consumes both
 * lifecycle events. Each connection can queue one result and one disconnect. */
struct link_event {
    struct bt_conn *conn;
    uint8_t error;
    bool down;
};
K_MSGQ_DEFINE(link_events, sizeof(struct link_event), 2 * CONFIG_BT_MAX_CONN, 4);

static void link_event(struct bt_conn *conn, uint8_t error, bool down)
{
    struct link_event event = {bt_conn_ref(conn), error, down};
    if (k_msgq_put(&link_events, &event, K_NO_WAIT)) {
        LOG_ERR("Link event queue full");
        bt_conn_unref(event.conn);
    }
}

static void connected(struct bt_conn *conn, uint8_t err)
{
    link_event(conn, err, false);
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    link_event(conn, reason, true);
}

static void params_updated(struct bt_conn *conn, uint16_t interval, uint16_t latency,
                           uint16_t timeout)
{
    LOG_INF("Negotiated supervision timeout %u ms", timeout * 10U);
}

BT_CONN_CB_DEFINE(friend_callbacks) = {
    .connected = connected,
    .disconnected = disconnected,
    .le_param_updated = params_updated,
};

static void report(const bt_addr_le_t *addr, int8_t rssi, uint8_t kind, struct net_buf_simple *buf)
{
    if ((kind != BT_GAP_ADV_TYPE_ADV_IND && kind != BT_GAP_ADV_TYPE_SCAN_RSP) ||
        bt_addr_le_eq(addr, &identity)) return;
    uint8_t mac[6];
    sys_memcpy_swap(mac, addr->a.val, sizeof(mac));
    uint32_t now = k_uptime_get_32();
    K_SPINLOCK(&scan_lock) {
        if (collecting) {
            friend_report(peers, mac, addr->type, buf->data, buf->len,
                          kind == BT_GAP_ADV_TYPE_SCAN_RSP, rssi, now, CONFIG_E_BADGE_FRIEND_RSSI);
        }
    }
}

/* Only the main loop owns state transitions and connection references. */
static struct {
    bool enabled, initialized, advertising, scanning, central;
    bool cancelling, dropping, disconnect_sent, waiting;
    uint32_t resume_at, exchange_ready_at, log_at, wait_until;
    struct bt_conn *pending, *link;
    struct friend_peer target;
    bt_addr_le_t address;
    struct friend_view view;
} app;

static int init_radio(void)
{
    if (app.initialized) return 0;
    int err = bt_enable(NULL);
    if (err && err != -EALREADY) return err;
    size_t count = 1;
    bt_id_get(&identity, &count);
    if (!count) return -ENODEV;
    uint8_t mac[6];
    sys_memcpy_swap(mac, identity.a.val, sizeof(mac));
    friend_profile(profile, mac);
    err = bt_set_name((char *)profile + 6);
    if (err) return err;
    app.initialized = true;
    LOG_INF("Local %s, entry threshold %d dBm", (char *)profile + 6, CONFIG_E_BADGE_FRIEND_RSSI);
    return 0;
}

static void stop_scan(void)
{
    K_SPINLOCK(&scan_lock) {
        collecting = false;
        memset(peers, 0, sizeof(peers));
    }
    if (app.scanning) {
        int err = bt_le_scan_stop();
        if (err && err != -EALREADY) {
            LOG_WRN("Stop scan: %d", err);
            return;
        }
        app.scanning = false;
    }
}

static void stop_adv(void)
{
    if (!app.advertising) return;
    int err = bt_le_adv_stop();
    if (err && err != -EALREADY) {
        LOG_WRN("Stop advertising: %d", err);
        return;
    }
    app.advertising = false;
}

static int start_search(void)
{
    int err = init_radio();
    if (err) return err;
    if (!app.advertising) {
        err = bt_le_adv_start(&adv_params, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
        if (err) return err;
        app.advertising = true;
    }
    if (!app.scanning) {
        err = bt_le_scan_start(&scan_params, report);
        if (err) return err;
        app.scanning = true;
    }
    K_SPINLOCK(&scan_lock) {
        collecting = true;
    }
    return 0;
}

static void clear_target(void)
{
    app.waiting = false;
    memset(&app.target, 0, sizeof(app.target));
    app.view = (struct friend_view){.stage = FRIEND_SEARCH};
}

static void cancel_pending(void)
{
    if (app.pending && !app.cancelling) {
        int err = bt_conn_disconnect(app.pending, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
        if (!err) app.cancelling = true;
    }
}

static void disconnect_on_exit(void)
{
    /* Only friend_close may begin a local disconnect. Keep retrying an exit
     * already in progress even if the user immediately reopens the page. */
    if ((app.enabled && !app.dropping) || !app.link || app.disconnect_sent) return;
    friend_channel_stop();
    exchange_stop();
    app.dropping = true;
    int err = bt_conn_disconnect(app.link, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
    app.disconnect_sent = !err || err == -ENOTCONN || err == -EALREADY;
    if (!app.disconnect_sent) LOG_WRN("Disconnect: %d", err);
}

void friend_open(void)
{
    app.enabled = true;
    app.resume_at = k_uptime_get_32();
    app.view.stage = FRIEND_SEARCH;
}

void friend_close(void)
{
    app.enabled = false;
    clear_target();
    stop_scan();
    stop_adv();
    cancel_pending();
    disconnect_on_exit();
}

static void restart_search(uint32_t now)
{
    clear_target();
    app.resume_at = now + 200;
}

static void begin_connection(uint32_t now)
{
    stop_scan();
    if (app.scanning) {
        restart_search(now);
        return;
    }
    app.view.stage = FRIEND_CONNECTING;
    if (!friend_initiator(profile, identity.type, &app.target)) {
        /* Keep ADV_IND active while the smaller badge finishes scanning. */
        app.waiting = true;
        app.wait_until = now + 5000;
        LOG_INF("Scan stopped, waiting for %s", app.view.name);
        return;
    }
    LOG_INF("Initiating to %s", app.view.name);
    int err = bt_conn_le_create(&app.address, &create_params, &link_params, &app.pending);
    if (err) {
        LOG_WRN("Create: %d", err);
        restart_search(now);
    }
}

enum admission { REJECT, BADGE, CLIENT };

static enum admission classify_link(struct bt_conn *conn, bool central, uint32_t now)
{
    if (!app.enabled || app.dropping || app.link) return REJECT;
    const bt_addr_le_t *addr = bt_conn_get_dst(conn);
    if (central || app.waiting) {
        /* An in-flight attempt is reserved for exactly one address and role. */
        if (app.waiting && (int32_t)(now - app.wait_until) >= 0) return REJECT;
        if (!app.target.near || !bt_addr_le_eq(addr, &app.address) ||
            central != friend_initiator(profile, identity.type, &app.target)) return REJECT;
        return BADGE;
    }
    if (app.pending || !app.scanning || !app.advertising) return REJECT;

    uint8_t mac[6];
    sys_memcpy_swap(mac, addr->a.val, sizeof(mac));
    int match;
    K_SPINLOCK(&scan_lock) {
        match = friend_incoming(peers, mac, addr->type, k_uptime_get_32());
        if (match >= 0) app.target = peers[match];
    }
    if (match == FRIEND_AMBIGUOUS) return REJECT;
    if (match == FRIEND_NONE) return CLIENT;
    return friend_initiator(profile, identity.type, &app.target) ? REJECT : BADGE;
}

static void accept_link(struct bt_conn *conn, bool central, uint32_t now)
{
    enum admission kind = classify_link(conn, central, now);
    if (!central) app.advertising = false; /* ADV_IND terminates on connection. */
    if (kind == REJECT) {
        LOG_WRN("Reject %s link: enabled=%d busy=%d waiting=%d stage=%d",
                central ? "outgoing" : "incoming", app.enabled, app.link != NULL,
                app.waiting, app.view.stage);
        bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
        if (!central && app.enabled) app.resume_at = now + 200;
        return;
    }
    app.waiting = false;
    app.link = bt_conn_ref(conn);
    app.central = central;
    app.exchange_ready_at = now + (central ? 180U : 0U);
    app.address = *bt_conn_get_dst(conn);
    stop_scan();
    stop_adv();
    cancel_pending();
    bt_addr_to_str(&app.address.a, app.view.address, sizeof(app.view.address));
    if (kind == CLIENT) {
        /* A phone does not advertise the badge UUIDs or run the private
         * profile handshake. Limit it to the test channel, on this page. */
        app.view.stage = FRIEND_CLIENT;
        strcpy(app.view.name, "BLE Client");
        friend_channel_start(conn, false);
        LOG_INF("BLE client %s connected, waiting for FE62 Notify", app.view.address);
        return;
    }
    memcpy(app.view.name, app.target.name, sizeof(app.view.name));
    app.view.stage = FRIEND_EXCHANGING;
    exchange_start(conn, central, profile, &app.target);
    LOG_INF("Connected as %s to %s (%u RSSI samples)", central ? "central" : "peripheral",
            app.view.name, app.target.count);
}

static void process_links(uint32_t now)
{
    struct link_event event;
    while (!k_msgq_get(&link_events, &event, K_NO_WAIT)) {
        struct bt_conn *conn = event.conn;
        bool outgoing = conn == app.pending;
        if (outgoing) {
            bt_conn_unref(app.pending);
            app.pending = NULL;
            app.cancelling = false;
        }
        if (event.down) {
            if (conn == app.link) {
                LOG_INF("Disconnected: 0x%02x, local exit=%d", event.error, app.dropping);
                friend_channel_stop();
                exchange_stop();
                bt_conn_unref(app.link);
                app.link = NULL;
                app.dropping = false;
                app.disconnect_sent = false;
                restart_search(now);
            }
        } else if (event.error) {
            LOG_WRN("Connection failed: 0x%02x", event.error);
            if (outgoing && app.enabled && !app.link) restart_search(now);
            if (!outgoing) app.advertising = false;
        } else {
            accept_link(conn, outgoing, now);
        }
        bt_conn_unref(conn);
    }
}

static bool select_target(void)
{
    struct friend_peer best = {0};
    uint32_t now;
    int index;
    K_SPINLOCK(&scan_lock) {
        now = k_uptime_get_32();
        index = friend_select(peers, now);
        int display = index >= 0 ? index : friend_discovered(peers, now);
        if (display >= 0) best = peers[display];
    }
    if (best.count && (int32_t)(now - app.log_at) >= 0) {
        LOG_INF("RSSI %s %d dBm", best.name, best.median);
        app.log_at = now + 1000;
    }
    if (index < 0) {
        clear_target();
        if (best.count) {
            app.view.stage = index == FRIEND_AMBIGUOUS ? FRIEND_CLOSER : FRIEND_FOUND;
            memcpy(app.view.name, best.name, sizeof(best.name));
            app.view.rssi = best.median;
        }
        return false;
    }
    bt_addr_le_t addr = {.type = best.type};
    sys_memcpy_swap(addr.a.val, best.mac, 6);
    if (!app.target.near || !bt_addr_le_eq(&app.address, &addr) ||
        strcmp(best.name, app.target.name)) {
        clear_target();
        app.address = addr;
        app.target = best;
        memcpy(app.view.name, best.name, sizeof(best.name));
        bt_addr_to_str(&addr.a, app.view.address, sizeof(app.view.address));
        app.view.stage = FRIEND_CONNECTING;
        LOG_INF("Near %s %s, RSSI %d", app.view.name, app.view.address, best.median);
    }
    app.view.rssi = best.median;
    return true;
}

void friend_send_random(void)
{
    if (!app.enabled || !app.link || app.dropping || !friend_has_channel(app.view.stage)) return;
    enum friend_tx_state state = app.view.frames.state;
    if (state != TX_READY && state != TX_SENT && state != TX_FAILED) return;
    uint8_t data[FRIEND_TEST_BYTES];
    sys_rand_get(data, sizeof(data));
    int err = friend_channel_send(FRIEND_PIPE_DATA, data, sizeof(data));
    if (err) LOG_WRN("Friend send: %d", err);
    friend_channel_snapshot(&app.view.frames);
}

const struct friend_view *friend_poll(uint32_t now)
{
    process_links(now);
    if (!app.enabled || app.dropping) {
        if (app.scanning) stop_scan();
        stop_adv();
        cancel_pending();
        disconnect_on_exit();
        return NULL;
    }
    if (app.link) {
        if (app.scanning) stop_scan();
        stop_adv();
        cancel_pending();
        if (friend_has_channel(app.view.stage)) {
            friend_channel_poll();
            friend_channel_snapshot(&app.view.frames);
            return &app.view;
        }
        if (app.pending || (int32_t)(now - app.exchange_ready_at) < 0) return &app.view;
        enum exchange_state result = exchange_poll(app.link);
        if (result == EXCHANGE_DONE) {
            app.view.stage = FRIEND_SUCCESS;
            friend_channel_start(app.link, app.central);
            LOG_INF("Friend %s %s", app.view.name, app.view.address);
        } else if (result == EXCHANGE_FAILED) {
            /* Never abandon an in-flight ATT request on a wall-clock timer.
             * Only retry a completed failure, and keep FE60 gated until verified. */
            LOG_WRN("Profile exchange failed, retrying on the same link");
            exchange_start(app.link, app.central, profile, &app.target);
            app.exchange_ready_at = now + 1000U;
        }
    } else if (app.waiting && (int32_t)(now - app.wait_until) < 0 && app.advertising) {
        return &app.view;
    } else if (!app.pending && (int32_t)(now - app.resume_at) >= 0) {
        if (app.waiting) clear_target();
        if (!app.advertising || !app.scanning || !collecting) {
            int err = start_search();
            if (err) {
                LOG_WRN("Start discovery: %d", err);
                stop_scan();
                stop_adv();
                clear_target();
                app.view.stage = FRIEND_RADIO_ERROR;
                app.resume_at = now + 1000;
                return &app.view;
            }
        }
        if (select_target()) begin_connection(now);
    }
    return &app.view;
}
