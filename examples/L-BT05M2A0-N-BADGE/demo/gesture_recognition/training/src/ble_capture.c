#include "capture.h"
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

#define CAPTURE_UUID(first) BT_UUID_128_ENCODE(first, 0x7b98, 0x4ad7, 0x88fd, 0x6bcd700bcf24)
#define SERVICE_UUID CAPTURE_UUID(0x2a1b9cd0)
#define INFO_UUID CAPTURE_UUID(0x2a1b9cd1)
#define CONTROL_UUID CAPTURE_UUID(0x2a1b9cd2)
#define STREAM_UUID CAPTURE_UUID(0x2a1b9cd3)
#define STREAM_ATTR 6
#define WIRE_VERSION 1
#define FRAME_SIZE 20
#define COMMAND_SIZE 10
#define SAMPLE_QUEUE_DEPTH 8
#define REPLY_QUEUE_DEPTH 4
#define NO_LABEL 0xff
#define MAX_LABEL 4
#define RANGE_MG 4000
#define SENSOR_ODR_HZ 125
#define RADIO_INTERVAL_MIN 12
#define RADIO_INTERVAL_MAX 24
#define RADIO_TIMEOUT 400

enum operation { OP_START = 1, OP_STOP, OP_MARK_BEGIN, OP_MARK_END };
enum frame_type { FRAME_DATA = 1, FRAME_ACK, FRAME_STATUS };
enum reply_code { WIRE_OK, WIRE_STATE, WIRE_SESSION, WIRE_SENSOR, WIRE_BUSY,
                  WIRE_INIT_ERROR, WIRE_READ_ERROR };

struct frame {
    uint8_t bytes[FRAME_SIZE];
};

struct control_request {
    uint32_t session;
    uint16_t id;
    uint8_t op;
    uint8_t label;
};

static struct k_spinlock s_lock;
static struct bt_conn *s_conn;
static uint64_t s_device_id;
static char s_name[sizeof("BADGE-GESTURE-FFFF")];
static enum capture_state s_sensor_state = CAPTURE_STARTING;
static uint32_t s_session;
static uint32_t s_next_seq;
static bool s_streaming;
static bool s_subscribed;
static bool s_disconnect;
static uint8_t s_label = NO_LABEL;
static struct control_request s_pending;
static struct control_request s_last_request;
static struct frame s_last_ack;
static struct frame s_samples[SAMPLE_QUEUE_DEPTH];
static struct frame s_replies[REPLY_QUEUE_DEPTH];
static uint8_t s_sample_read, s_sample_count;
static uint8_t s_reply_read, s_reply_count;

K_SEM_DEFINE(ble_ready, 0, 1);

static ssize_t read_info(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                         void *buf, uint16_t len, uint16_t offset)
{
    uint8_t data[FRAME_SIZE] = {WIRE_VERSION, 3};

    sys_put_le16(CAPTURE_SAMPLE_PERIOD_MS, data + 2);
    sys_put_le16(RANGE_MG, data + 4);
    sys_put_le16(SENSOR_ODR_HZ, data + 6);
    sys_put_le64(s_device_id, data + 8);
    return bt_gatt_attr_read(conn, attr, buf, len, offset, data, sizeof(data));
}

static void clear_session(void)
{
    s_streaming = false;
    s_label = NO_LABEL;
    s_session = 0;
    s_pending.id = 0;
    s_last_request.id = 0;
    s_sample_count = 0;
    s_reply_count = 0;
    s_disconnect = false;
}

static void subscription_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
    ARG_UNUSED(attr);
    const k_spinlock_key_t key = k_spin_lock(&s_lock);

    s_subscribed = value == BT_GATT_CCC_NOTIFY;
    if (!s_subscribed) {
        clear_session();
    }
    k_spin_unlock(&s_lock, key);
}

static void enqueue_reply(const struct frame *reply)
{
    if (s_reply_count == ARRAY_SIZE(s_replies)) {
        s_disconnect = true;
    } else {
        const size_t index = (s_reply_read + s_reply_count) % ARRAY_SIZE(s_replies);

        s_replies[index] = *reply;
        s_reply_count++;
    }
}

static struct frame response(uint8_t type, const struct control_request *request,
                             uint8_t code, uint32_t seq, uint32_t t_ms)
{
    struct frame frame = {.bytes = {WIRE_VERSION, type}};

    sys_put_le32(request->session, frame.bytes + 2);
    sys_put_le16(request->id, frame.bytes + 6);
    frame.bytes[8] = request->op;
    frame.bytes[9] = code;
    sys_put_le32(seq, frame.bytes + 10);
    sys_put_le32(t_ms, frame.bytes + 14);
    frame.bytes[18] = s_label;
    frame.bytes[19] = s_streaming;
    return frame;
}

static bool same_request(const struct control_request *a, const struct control_request *b)
{
    return a->session == b->session && a->id == b->id && a->op == b->op && a->label == b->label;
}

static uint8_t submit_request(const struct control_request *request)
{
    if (s_pending.id != 0) {
        return same_request(request, &s_pending) ? WIRE_OK : WIRE_BUSY;
    }
    if (s_last_request.id != 0 && same_request(request, &s_last_request)) {
        enqueue_reply(&s_last_ack);
        return WIRE_OK;
    }
    if (request->op == OP_START && !s_streaming && request->session != s_session) {
        s_session = request->session;
        s_last_request.id = 0;
    }
    if (request->session != s_session || request->id <= s_last_request.id) {
        return WIRE_SESSION;
    }
    s_pending = *request;
    return WIRE_OK;
}

static ssize_t write_control(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                             const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
    ARG_UNUSED(attr);
    if (offset != 0) {
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
    }
    if (len != COMMAND_SIZE || buf == NULL) {
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
    }
    const uint8_t *data = buf;
    const struct control_request request = {
        .op = data[1], .id = sys_get_le16(data + 2),
        .session = sys_get_le32(data + 4), .label = data[8],
    };
    const bool label_ok = request.op <= OP_STOP ? request.label == NO_LABEL :
                                                request.label <= MAX_LABEL;

    if (flags != 0 || data[0] != WIRE_VERSION || data[9] != 0 || request.id == 0 ||
        request.session == 0 || request.op < OP_START || request.op > OP_MARK_END || !label_ok) {
        return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
    }
    const k_spinlock_key_t key = k_spin_lock(&s_lock);

    if (conn != s_conn || !s_subscribed) {
        k_spin_unlock(&s_lock, key);
        return BT_GATT_ERR(BT_ATT_ERR_CCC_IMPROPER_CONF);
    }
    const uint8_t result = submit_request(&request);

    if (result != WIRE_OK) {
        const struct frame reply = response(FRAME_ACK, &request, result, 0, 0);

        enqueue_reply(&reply);
    }
    k_spin_unlock(&s_lock, key);
    k_sem_give(&ble_ready);
    return len;
}

BT_GATT_SERVICE_DEFINE(gesture_capture_service,
    BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_128(SERVICE_UUID)),
    BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(INFO_UUID), BT_GATT_CHRC_READ,
                           BT_GATT_PERM_READ, read_info, NULL, NULL),
    BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(CONTROL_UUID), BT_GATT_CHRC_WRITE,
                           BT_GATT_PERM_WRITE, NULL, write_control, NULL),
    BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(STREAM_UUID), BT_GATT_CHRC_NOTIFY,
                           BT_GATT_PERM_NONE, NULL, NULL, NULL),
    BT_GATT_CCC(subscription_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE));

static uint8_t apply_request(const struct control_request *request, enum capture_state sensor)
{
    if (request->op == OP_START) {
        if (s_streaming) {
            return WIRE_STATE;
        }
        if (sensor != CAPTURE_VALID) {
            return WIRE_SENSOR;
        }
        s_streaming = true;
        return WIRE_OK;
    }
    if (!s_streaming) {
        return WIRE_STATE;
    }
    if (request->op == OP_STOP) {
        s_streaming = false;
        s_label = NO_LABEL;
        s_sample_count = 0;
        return WIRE_OK;
    }
    if (sensor != CAPTURE_VALID) {
        return WIRE_SENSOR;
    }
    if (request->op == OP_MARK_BEGIN ? s_label != NO_LABEL : s_label != request->label) {
        return WIRE_STATE;
    }
    s_label = request->op == OP_MARK_BEGIN ? request->label : NO_LABEL;
    return WIRE_OK;
}

static void enqueue_sample(const struct capture_sample *sample)
{
    if (s_sample_count == ARRAY_SIZE(s_samples)) {
        s_sample_read = (s_sample_read + 1) % ARRAY_SIZE(s_samples);
        s_sample_count--;
    }
    const size_t index = (s_sample_read + s_sample_count) % ARRAY_SIZE(s_samples);
    uint8_t *data = s_samples[index].bytes;

    data[0] = WIRE_VERSION;
    data[1] = FRAME_DATA;
    sys_put_le32(s_session, data + 2);
    sys_put_le32(sample->sequence, data + 6);
    sys_put_le32((uint32_t)sample->captured_ms, data + 10);
    sys_put_le16((uint16_t)sample->mg.x, data + 14);
    sys_put_le16((uint16_t)sample->mg.y, data + 16);
    sys_put_le16((uint16_t)sample->mg.z, data + 18);
    s_sample_count++;
}

void capture_ble_publish(const struct capture_sample *sample)
{
    if (sample == NULL) {
        return;
    }
    const k_spinlock_key_t key = k_spin_lock(&s_lock);
    const bool valid = sample->state == CAPTURE_VALID;
    const bool was_streaming = s_streaming;
    const bool changed = s_sensor_state != sample->state;
    const uint32_t seq = sample->state == CAPTURE_INIT_ERROR ? s_next_seq : sample->sequence;
    const uint32_t t_ms = (uint32_t)sample->captured_ms;

    s_sensor_state = sample->state;
    if (sample->state != CAPTURE_INIT_ERROR) {
        s_next_seq = seq + 1;
    }
    if (!s_subscribed) {
        k_spin_unlock(&s_lock, key);
        return;
    }
    if (was_streaming && changed) {
        if (!valid) {
            s_sample_count = 0;
            s_label = NO_LABEL;
        }
        const struct control_request status = {.session = s_session};
        const uint8_t code = valid ? WIRE_OK :
            sample->state == CAPTURE_INIT_ERROR ? WIRE_INIT_ERROR : WIRE_READ_ERROR;
        const struct frame event = response(FRAME_STATUS, &status, code, seq, t_ms);

        enqueue_reply(&event);
    }
    if (s_pending.id != 0) {
        const uint8_t code = apply_request(&s_pending, sample->state);

        s_last_request = s_pending;
        s_pending.id = 0;
        s_last_ack = response(FRAME_ACK, &s_last_request, code,
                              code == WIRE_OK ? seq : 0, code == WIRE_OK ? t_ms : 0);
        enqueue_reply(&s_last_ack);
    }
    if (s_streaming && valid) {
        enqueue_sample(sample);
    }
    const bool wake = s_reply_count != 0 || s_sample_count != 0 || s_disconnect;

    k_spin_unlock(&s_lock, key);
    if (wake) {
        k_sem_give(&ble_ready);
    }
}

static const uint8_t s_service_uuid[GESTURE_SERVICE_BYTES] = { SERVICE_UUID };

static void connected(struct bt_conn *conn, uint8_t err)
{
    if (0 != err || NULL == conn) {
        gesture_adv_disconnected();
        return;
    }
    const k_spinlock_key_t key = k_spin_lock(&s_lock);

    s_conn = bt_conn_ref(conn);
    s_subscribed = false;
    clear_session();
    k_spin_unlock(&s_lock, key);
    gesture_adv_connected();
    (void)bt_conn_le_param_update(conn, BT_LE_CONN_PARAM(RADIO_INTERVAL_MIN, RADIO_INTERVAL_MAX,
                                                        0, RADIO_TIMEOUT));
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    ARG_UNUSED(reason);
    const k_spinlock_key_t key = k_spin_lock(&s_lock);
    struct bt_conn *old = NULL;

    if (s_conn == conn) {
        old = s_conn;
        s_conn = NULL;
        s_subscribed = false;
        clear_session();
    }
    k_spin_unlock(&s_lock, key);
    if (old != NULL) {
        gesture_adv_disconnected();
        bt_conn_unref(old);
    }
}

static void interval_updated(struct bt_conn *conn, uint16_t interval, uint16_t latency,
                             uint16_t timeout)
{
    ARG_UNUSED(conn);
    LOG_INF("BLE 连接参数，间隔 %u × 1.25 ms，延迟 %u，超时 %u × 10 ms",
            (unsigned int)interval, (unsigned int)latency, (unsigned int)timeout);
}

BT_CONN_CB_DEFINE(gesture_capture_connection) = {
    .connected = connected,
    .disconnected = disconnected,
    .recycled = gesture_adv_recycled,
    .le_param_updated = interval_updated,
};

static void ble_thread(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    uint8_t uid[8] = {0};
    const ssize_t size = hwinfo_get_device_id(uid, sizeof(uid));

    s_device_id = sys_get_le64(uid);
    if (size != sizeof(uid) || s_device_id == 0) {
        LOG_ERR("无法读取 8 字节设备 ID");
        return;
    }
    snprintk(s_name, sizeof(s_name), "BADGE-GESTURE-%04X", (unsigned int)(s_device_id & 0xffff));
    int rc = bt_enable(NULL);

    if (rc == 0) {
        rc = bt_set_name(s_name);
    }
    if (rc != 0) {
        LOG_ERR("手势采集 BLE 初始化失败: %d", rc);
        return;
    }
    gesture_adv_start(s_name, s_service_uuid);

    for (;;) {
        k_sem_take(&ble_ready, K_FOREVER);
        for (;;) {
            struct frame frame = {0};
            const k_spinlock_key_t key = k_spin_lock(&s_lock);
            const bool disconnect = s_disconnect;
            const bool priority = s_reply_count != 0;

            if (s_conn == NULL || !s_subscribed ||
                (!disconnect && !priority && s_sample_count == 0)) {
                k_spin_unlock(&s_lock, key);
                break;
            }
            struct bt_conn *conn = bt_conn_ref(s_conn);

            if (disconnect) {
                s_disconnect = false;
            } else if (priority) {
                frame = s_replies[s_reply_read];
                s_reply_read = (s_reply_read + 1) % ARRAY_SIZE(s_replies);
                s_reply_count--;
            } else {
                frame = s_samples[s_sample_read];
                s_sample_read = (s_sample_read + 1) % ARRAY_SIZE(s_samples);
                s_sample_count--;
            }
            k_spin_unlock(&s_lock, key);

            if (disconnect) {
                (void)bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
            } else {
                const int result = bt_gatt_notify(conn, &gesture_capture_service.attrs[STREAM_ATTR],
                                                  frame.bytes, sizeof(frame.bytes));

                if (priority && result != 0) {
                    LOG_WRN("手势采集 BLE 应答发送失败: %d", result);
                    (void)bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
                }
            }
            bt_conn_unref(conn);
        }
    }
}

K_THREAD_DEFINE(gesture_ble_thread, 3072, ble_thread, NULL, NULL, NULL, 8, 0, 0);
