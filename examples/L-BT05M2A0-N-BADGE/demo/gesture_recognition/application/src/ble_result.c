#include "result.h"
#include "gesture_adv.h"

#include <errno.h>
#include <string.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/drivers/hwinfo.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/printk.h>

LOG_MODULE_REGISTER(gesture_ble, LOG_LEVEL_INF);

#define APP_UUID(first) BT_UUID_128_ENCODE(first, 0x7b98, 0x4ad7, 0x88fd, 0x6bcd700bcf24)
#define SERVICE_UUID APP_UUID(0x2a1b9ce0)
#define RESULT_UUID APP_UUID(0x2a1b9ce1)
#define RESULT_ATTR 2
#define FRAME_SIZE 16
#define PROTOCOL_VERSION 1


static char s_name[sizeof("BADGE-APP-FFFF")];
static struct k_spinlock s_lock;
static struct bt_conn *s_conn;
static uint32_t s_generation;
static bool s_notify;
static bool s_overflow;
static uint8_t s_status = PREPARING;
struct queued_result {
    struct result data;
    uint32_t generation;
};
K_MSGQ_DEFINE(s_queue, sizeof(struct queued_result), 8, 4);

static void enqueue_locked(const struct result *data)
{
    const struct queued_result pending = { .data = *data, .generation = s_generation };
    if (k_msgq_put(&s_queue, &pending, K_NO_WAIT) && STATUS == data->type) {
        s_overflow = true;
    }
}

void send_ble(const struct result *record)
{
    if (NULL == record) {
        return;
    }
    const k_spinlock_key_t key = k_spin_lock(&s_lock);
    if (STATUS == record->type) {
        s_status = record->code;
    }
    if (s_notify && NULL != s_conn) {
        enqueue_locked(record);
    }
    k_spin_unlock(&s_lock, key);
}

static void subscription_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
    ARG_UNUSED(attr);
    const k_spinlock_key_t key = k_spin_lock(&s_lock);
    s_notify = BT_GATT_CCC_NOTIFY == value;
    ++s_generation;
    s_overflow = false;
    if (s_notify && NULL != s_conn) {
        const struct result current = {
            .type = STATUS, .code = s_status, .ms = k_uptime_get(),
        };
        enqueue_locked(&current);
    }
    k_spin_unlock(&s_lock, key);
    LOG_INF("应用通知订阅 %u", (unsigned int)value);
}

BT_GATT_SERVICE_DEFINE(s_service,
    BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_128(SERVICE_UUID)),
    BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(RESULT_UUID), BT_GATT_CHRC_NOTIFY,
                           BT_GATT_PERM_NONE, NULL, NULL, NULL),
    BT_GATT_CCC(subscription_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE));

static const uint8_t s_service_uuid[GESTURE_SERVICE_BYTES] = { SERVICE_UUID };

static void connected(struct bt_conn *conn, uint8_t err)
{
    if (0 != err || NULL == conn) {
        gesture_adv_disconnected();
        return;
    }
    const k_spinlock_key_t key = k_spin_lock(&s_lock);
    s_conn = bt_conn_ref(conn);
    s_notify = false;
    ++s_generation;
    k_spin_unlock(&s_lock, key);
    gesture_adv_connected();
    struct bt_conn_info info;
    const int info_rc = bt_conn_get_info(conn, &info);
    if (0 == info_rc) {
        LOG_INF("BLE 初始间隔 %u us，延迟 %u，超时 %u ms",
                (unsigned int)info.le.interval_us, (unsigned int)info.le.latency,
                (unsigned int)info.le.timeout * 10U);
    } else {
        LOG_WRN("BLE 读取初始连接参数失败 %d", info_rc);
    }
    LOG_INF("BLE 请求间隔 %u~%u us，延迟 %u，超时 %u ms",
            CONFIG_BT_PERIPHERAL_PREF_MIN_INT * 1250U,
            CONFIG_BT_PERIPHERAL_PREF_MAX_INT * 1250U,
            (unsigned int)CONFIG_BT_PERIPHERAL_PREF_LATENCY,
            CONFIG_BT_PERIPHERAL_PREF_TIMEOUT * 10U);
    const int rc = bt_conn_le_param_update(conn,
        BT_LE_CONN_PARAM(CONFIG_BT_PERIPHERAL_PREF_MIN_INT, CONFIG_BT_PERIPHERAL_PREF_MAX_INT,
                         CONFIG_BT_PERIPHERAL_PREF_LATENCY, CONFIG_BT_PERIPHERAL_PREF_TIMEOUT));
    if (0 != rc && -EALREADY != rc) {
        LOG_WRN("BLE 参数请求失败 %d", rc);
    }
}

static void interval_updated(struct bt_conn *conn, uint16_t interval, uint16_t latency,
                             uint16_t timeout)
{
    ARG_UNUSED(conn);
    LOG_INF("BLE 协商间隔 %u us，延迟 %u，超时 %u ms",
            (unsigned int)interval * 1250U, (unsigned int)latency, (unsigned int)timeout * 10U);
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    const k_spinlock_key_t key = k_spin_lock(&s_lock);
    struct bt_conn *old = NULL;
    if (s_conn == conn) {
        old = s_conn;
        s_conn = NULL;
        s_notify = false;
        ++s_generation;
    }
    k_spin_unlock(&s_lock, key);
    if (NULL != old) {
        gesture_adv_disconnected();
        bt_conn_unref(old);
    }
    LOG_INF("BLE 断开 %u", (unsigned int)reason);
}

BT_CONN_CB_DEFINE(s_callbacks) = {
    .connected = connected, .disconnected = disconnected, .recycled = gesture_adv_recycled,
    .le_param_updated = interval_updated,
};

static void ble_thread(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    uint8_t uid[8] = {0};
    if (sizeof(uid) != hwinfo_get_device_id(uid, sizeof(uid)) || 0 == sys_get_le64(uid)) {
        LOG_ERR("设备 ID 无效");
        return;
    }
    snprintk(s_name, sizeof(s_name), "BADGE-APP-%04X", (unsigned int)sys_get_le16(uid));
    int rc = bt_enable(NULL);
    if (0 == rc) {
        rc = bt_set_name(s_name);
    }
    if (0 != rc) {
        LOG_ERR("蓝牙初始化失败 %d", rc);
        return;
    }
    gesture_adv_start(s_name, s_service_uuid);
    struct queued_result item = {0};
    for (;;) {
        k_msgq_get(&s_queue, &item, K_FOREVER);
        const k_spinlock_key_t key = k_spin_lock(&s_lock);
        struct bt_conn *conn = (s_notify && s_conn && s_generation == item.generation)
            ? bt_conn_ref(s_conn) : NULL;
        const bool overflow = s_overflow;
        k_spin_unlock(&s_lock, key);
        if (NULL == conn) {
            continue;
        }
        const struct result *r = &item.data;
        uint8_t frame[FRAME_SIZE] = {PROTOCOL_VERSION, r->type, r->code, r->confidence};
        sys_put_le32(r->seq, &frame[4]);
        sys_put_le64(r->ms, &frame[8]);
        rc = overflow ? -ENOBUFS :
            bt_gatt_notify(conn, &s_service.attrs[RESULT_ATTR], frame, sizeof(frame));
        if (0 != rc) {
            LOG_WRN("BLE 发送失败 %d", rc);
            if (overflow || STATUS == r->type) {
                (void)bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
            }
        } else if (STATUS == r->type) {
            LOG_INF("BLE 已发送状态 %u", (unsigned int)r->code);
        }
        bt_conn_unref(conn);
    }
}

K_THREAD_DEFINE(s_ble_thread, 3072, ble_thread, NULL, NULL, NULL, 8, 0, 0);
