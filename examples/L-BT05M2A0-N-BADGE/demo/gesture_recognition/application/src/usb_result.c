#include "result.h"

#include <errno.h>
#include <stdarg.h>
#include <zephyr/sys/atomic.h>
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
#define SERIAL_RECORD_CAPACITY 128

static const struct device *const serial = DEVICE_DT_GET(DT_ALIAS(liot_cdc_acm_uart));
USBD_DEVICE_DEFINE(gesture_usb, DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0)),
                   USB_TEST_VID, USB_TEST_PID);
USBD_DESC_LANG_DEFINE(gesture_usb_lang);
USBD_DESC_MANUFACTURER_DEFINE(gesture_usb_vendor, "Lierda");
USBD_DESC_PRODUCT_DEFINE(gesture_usb_product, "BADGE Gesture Recognition");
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

static atomic_t s_fault;
static void report_fault(int status);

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

        if (ready) {
            session.opened_ms = k_uptime_get();
            uart_irq_rx_enable(serial);
        } else {
            end_request_locked(-ENOTCONN);
            uart_irq_rx_disable(serial);
        }
    }
    k_spin_unlock(&usb_lock, key);

    if (ready && !was_ready) {
        report_fault(atomic_get(&s_fault));
    }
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

struct serial_line {
    uint32_t generation;
    char text[SERIAL_RECORD_CAPACITY];
};

K_MSGQ_DEFINE(s_lines, sizeof(struct serial_line), 12, 4);


static void enqueue_text(const char *text)
{
    const struct usb_session link = current_session();
    if (NULL == text || !session_ready(&link)) {
        return;
    }
    struct serial_line line = {.generation = link.generation};
    const int n = snprintk(line.text, sizeof(line.text), "%s\r\n", text);
    if (0 < n && n < sizeof(line.text)) {
        (void)k_msgq_put(&s_lines, &line, K_NO_WAIT);
    }
}

void write_debug(const char *format, ...)
{
    const struct usb_session link = current_session();
    if (NULL == format || !session_ready(&link)) {
        return;
    }
    char line[SERIAL_RECORD_CAPACITY] = "DEBUG,";
    va_list args;
    va_start(args, format);
    vsnprintk(line + sizeof("DEBUG,") - 1, sizeof(line) - sizeof("DEBUG,") + 1, format, args);
    va_end(args);
    enqueue_text(line);
}

static void report_fault(int status)
{
    switch (status) {
    case INIT_ERROR: enqueue_text("ERR,INIT"); break;
    case READ_ERROR: enqueue_text("ERR,READ"); break;
    case MODEL_ERROR: enqueue_text("ERR,MODEL"); break;
    default: break;
    }
}

void send_usb(const struct result *record)
{
    if (NULL == record) {
        return;
    }
    if (STATUS == record->type) {
        atomic_set(&s_fault, record->code);
        report_fault(record->code);
        return;
    }
    const char *label = NULL;
    switch (record->code) {
    case LEFT: label = "SWIPE_LEFT"; break;
    case RIGHT: label = "SWIPE_RIGHT"; break;
    case DOUBLE_SHAKE: label = "DOUBLE_SHAKE"; break;
    default: return;
    }
    char text[SERIAL_RECORD_CAPACITY] = {0};
    snprintk(text, sizeof(text), "GESTURE,%" PRIu32 ",%" PRIu64 ",%s,%u",
             record->seq, record->ms, label, (unsigned int)record->confidence);
    enqueue_text(text);
}

static void usb_thread(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    const int rc = serial_start();
    if (0 != rc) {
        LOG_ERR("USB 初始化失败 %d", rc);
        return;
    }
    LOG_INF("USB CDC 调试就绪");
    struct serial_line line = {0};
    bool partial = false;
    for (;;) {
        k_msgq_get(&s_lines, &line, K_FOREVER);
        const struct usb_session link = current_session();
        if (link.generation != line.generation || !session_ready(&link)) {
            continue;
        }
        size_t accepted = 0;
        if (partial && write_record(line.generation, "\r\n", 2, &accepted)) {
            continue;
        }
        const int result = write_record(line.generation, line.text, strlen(line.text), &accepted);
        partial = (0 != result && 0 != accepted);
    }
}

K_THREAD_DEFINE(s_usb, 3072, usb_thread, NULL, NULL, NULL, 8, 0, 0);
