#include "capture.h"

#include <errno.h>
#include <inttypes.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>
#include <zephyr/usb/usbd.h>

LOG_MODULE_REGISTER(gesture_usb, LOG_LEVEL_INF);

#define USB_TEST_VID 0x1209
#define USB_TEST_PID 0x0001
#define USB_TX_TIMEOUT_MS 50
#define SERIAL_RECORD_CAPACITY 64

static const struct device *const serial = DEVICE_DT_GET(DT_ALIAS(liot_cdc_acm_uart));
USBD_DEVICE_DEFINE(gesture_usb, DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0)),
                   USB_TEST_VID, USB_TEST_PID);
USBD_DESC_LANG_DEFINE(gesture_usb_lang);
USBD_DESC_MANUFACTURER_DEFINE(gesture_usb_vendor, "Lierda");
USBD_DESC_PRODUCT_DEFINE(gesture_usb_product, "BADGE Gesture Capture");
USBD_DESC_SERIAL_NUMBER_DEFINE(gesture_usb_serial);
USBD_DESC_CONFIG_DEFINE(gesture_usb_desc, "CDC ACM FS");
USBD_CONFIGURATION_DEFINE(gesture_usb_config, 0, 50, &gesture_usb_desc);

struct usb_session {
    uint32_t generation;
    int64_t opened_ms;
    bool configured;
    bool dtr;
    bool suspended;
};

static struct k_spinlock usb_lock;
static struct usb_session session;
static struct {
    const char *data;
    size_t size;
    size_t accepted;
    int result;
    bool active;
} request;
K_SEM_DEFINE(transfer_finished, 0, 1);
K_SEM_DEFINE(capture_changed, 0, 1);

void capture_serial_wake(void)
{
    k_sem_give(&capture_changed);
}

static bool session_ready(const struct usb_session *link)
{
    return link->configured && link->dtr && !link->suspended;
}

static void end_request_locked(int error)
{
    if (request.active) {
        uart_irq_tx_disable(serial);
        request.active = false;
        request.result = error;
        k_sem_give(&transfer_finished);
    }
}

static void serial_irq(const struct device *port, void *context)
{
    ARG_UNUSED(context);
    if (!uart_irq_update(port)) {
        return;
    }
    if (uart_irq_rx_ready(port)) {
        uint8_t discarded[32];

        (void)uart_fifo_read(port, discarded, sizeof(discarded));
    }
    if (!uart_irq_tx_ready(port)) {
        return;
    }
    const k_spinlock_key_t key = k_spin_lock(&usb_lock);

    if (!request.active) {
        uart_irq_tx_disable(port);
    } else if (!session_ready(&session)) {
        end_request_locked(-ENOTCONN);
    } else {
        const uint8_t *pending = (const uint8_t *)request.data + request.accepted;
        int filled = uart_fifo_fill(port, pending, request.size - request.accepted);

        if (filled < 0) {
            end_request_locked(filled);
        } else {
            request.accepted += (size_t)filled;
            if (request.accepted == request.size) {
                end_request_locked(0);
            }
        }
    }
    k_spin_unlock(&usb_lock, key);
}

static void usb_message(struct usbd_context *usb, const struct usbd_msg *message)
{
    if (message->type == USBD_MSG_VBUS_READY) {
        const int result = usbd_enable(usb);

        if (result != 0 && result != -EALREADY) {
            LOG_ERR("USB 使能失败: %d", result);
        }
        return;
    }

    uint32_t dtr = 0;
    if (message->type == USBD_MSG_CDC_ACM_CONTROL_LINE_STATE &&
        (message->dev != serial || uart_line_ctrl_get(serial, UART_LINE_CTRL_DTR, &dtr))) {
        return;
    }

    const k_spinlock_key_t key = k_spin_lock(&usb_lock);
    const bool was_ready = session_ready(&session);

    switch (message->type) {
    case USBD_MSG_VBUS_REMOVED:
    case USBD_MSG_RESET:
    case USBD_MSG_UDC_ERROR:
    case USBD_MSG_STACK_ERROR:
        session.configured = false;
        session.dtr = false;
        session.suspended = false;
        break;
    case USBD_MSG_CONFIGURATION:
        session.configured = message->status != 0;
        if (!session.configured) {
            session.dtr = false;
        }
        break;
    case USBD_MSG_SUSPEND:
        session.suspended = true;
        break;
    case USBD_MSG_RESUME:
        session.suspended = false;
        break;
    case USBD_MSG_CDC_ACM_CONTROL_LINE_STATE:
        session.dtr = dtr != 0;
        break;
    default:
        break;
    }
    const bool ready = session_ready(&session);

    if (ready != was_ready) {
        session.generation++;
        capture_serial_wake();
        if (ready) {
            session.opened_ms = k_uptime_get();
            uart_irq_rx_enable(serial);
        } else {
            end_request_locked(-ENOTCONN);
            uart_irq_rx_disable(serial);
        }
    }
    k_spin_unlock(&usb_lock, key);

    if (message->type == USBD_MSG_VBUS_REMOVED) {
        (void)usbd_disable(usb);
    }
}

static int serial_start(void)
{
    if (!device_is_ready(serial)) {
        return -ENODEV;
    }
    int result = uart_irq_callback_user_data_set(serial, serial_irq, NULL);
    struct usbd_desc_node *const descriptors[] = {
        &gesture_usb_lang, &gesture_usb_vendor, &gesture_usb_product, &gesture_usb_serial,
    };

    for (size_t index = 0; result == 0 && index < ARRAY_SIZE(descriptors); ++index) {
        result = usbd_add_descriptor(&gesture_usb, descriptors[index]);
    }
    if (result == 0) {
        result = usbd_add_configuration(&gesture_usb, USBD_SPEED_FS, &gesture_usb_config);
    }
    if (result == 0) {
        result = usbd_register_class(&gesture_usb, "cdc_acm_0", USBD_SPEED_FS, 1);
    }
    if (result == 0) {
        usbd_device_set_code_triple(&gesture_usb, USBD_SPEED_FS, USB_BCC_MISCELLANEOUS, 2, 1);
        usbd_self_powered(&gesture_usb, false);
        result = usbd_msg_register_cb(&gesture_usb, usb_message);
    }
    if (result == 0) {
        result = usbd_init(&gesture_usb);
    }
    if (result == 0 && !usbd_can_detect_vbus(&gesture_usb)) {
        result = usbd_enable(&gesture_usb);
        if (result != 0) {
            (void)usbd_shutdown(&gesture_usb);
        }
    }
    return result;
}

static struct usb_session current_session(void)
{
    const k_spinlock_key_t key = k_spin_lock(&usb_lock);
    const struct usb_session snapshot = session;

    k_spin_unlock(&usb_lock, key);
    return snapshot;
}

static int write_record(uint32_t generation, const char *record, size_t size, size_t *accepted)
{
    *accepted = 0;
    k_sem_reset(&transfer_finished);
    k_spinlock_key_t key = k_spin_lock(&usb_lock);

    if (!session_ready(&session) || session.generation != generation) {
        k_spin_unlock(&usb_lock, key);
        return -ENOTCONN;
    }
    request.data = record;
    request.size = size;
    request.accepted = 0;
    request.result = 0;
    request.active = true;
    uart_irq_tx_enable(serial);
    k_spin_unlock(&usb_lock, key);

    const int wait_result = k_sem_take(&transfer_finished, K_MSEC(USB_TX_TIMEOUT_MS));

    key = k_spin_lock(&usb_lock);
    if (wait_result != 0) {
        end_request_locked(-ETIMEDOUT);
    }
    *accepted = request.accepted;
    const int result = request.result;

    request.data = NULL;
    k_spin_unlock(&usb_lock, key);
    return result;
}

static int format_record(char *line, size_t capacity, const struct capture_sample *sample)
{
    switch (sample->state) {
    case CAPTURE_VALID:
        return snprintk(line, capacity, "DATA,%" PRIu32 ",%" PRIu64 ",%" PRId32
                        ",%" PRId32 ",%" PRId32 "\r\n",
                        sample->sequence, sample->captured_ms, sample->mg.x,
                        sample->mg.y, sample->mg.z);
    case CAPTURE_INIT_ERROR:
        return snprintk(line, capacity, "ERR,INIT\r\n");
    case CAPTURE_READ_ERROR:
        return snprintk(line, capacity, "ERR,READ\r\n");
    default:
        return 0;
    }
}

static void usb_thread(void *unused1, void *unused2, void *unused3)
{
    ARG_UNUSED(unused1);
    ARG_UNUSED(unused2);
    ARG_UNUSED(unused3);

    const int startup = serial_start();

    if (startup != 0) {
        LOG_ERR("手势采集 USB 串口初始化失败: %d", startup);
        return;
    }

    LOG_INF("手势采集 USB 串口已初始化，等待主机打开 DTR");
    uint32_t generation = 0;
    uint32_t last_sequence = 0;
    uint32_t reported_error = 0;
    uint32_t dropped = 0;
    bool sent_data = false;
    bool partial = false;

    for (;;) {
        k_sem_take(&capture_changed, K_FOREVER);
        const struct usb_session link = current_session();

        if (generation != link.generation) {
            generation = link.generation;
            sent_data = false;
            reported_error = 0;
        }
        if (!session_ready(&link)) {
            continue;
        }

        struct capture_sample sample = {0};
        capture_snapshot(&sample);
        const bool fresh_data = sample.state == CAPTURE_VALID &&
            (!sent_data || last_sequence != sample.sequence) &&
            sample.captured_ms > (uint64_t)link.opened_ms;
        const bool new_error = sample.state != CAPTURE_STARTING &&
            sample.state != CAPTURE_VALID && sample.state_sequence != reported_error;

        if (!fresh_data && !new_error) {
            continue;
        }

        char line[SERIAL_RECORD_CAPACITY + 2] = {0};
        const size_t prefix = partial ? 2 : 0;

        if (partial) {
            memcpy(line, "\r\n", prefix);
        }
        const int length = format_record(line + prefix, sizeof(line) - prefix, &sample);
        if (length <= 0 || (size_t)length >= sizeof(line) - prefix) {
            continue;
        }

        size_t accepted = 0;
        const size_t size = prefix + (size_t)length;
        const int result = write_record(generation, line, size, &accepted);

        if (fresh_data) {
            last_sequence = sample.sequence;
            sent_data = true;
        }
        if (result == 0 && accepted == size) {
            if (new_error) {
                reported_error = sample.state_sequence;
            }
            partial = false;
        } else {
            partial = partial || accepted != 0;
            if (++dropped == 1 || dropped % 100 == 0) {
                LOG_WRN("手势采集 USB 丢弃记录次数 %u，最近错误 %d", dropped, result);
            }
        }
    }
}

K_THREAD_DEFINE(gesture_usb_thread, 3072, usb_thread, NULL, NULL, NULL, 8, 0, 0);
