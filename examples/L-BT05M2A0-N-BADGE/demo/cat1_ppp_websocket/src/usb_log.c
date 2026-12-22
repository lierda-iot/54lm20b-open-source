#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/logging/log_backend.h>
#include <zephyr/logging/log_output.h>
#include <zephyr/usb/usbd.h>
#include "usb_log_history.h"

LOG_MODULE_REGISTER(badge_usb, LOG_LEVEL_INF);

BUILD_ASSERT(IS_ENABLED(CONFIG_UART_21_ASYNC) &&
             DT_SAME_NODE(DT_CHOSEN(zephyr_ppp_uart), DT_NODELABEL(uart21)),
             "CAT1 requires async UART21");

static const struct device *const serial = DEVICE_DT_GET(DT_NODELABEL(badge_cdc_acm));
USBD_DEVICE_DEFINE(badge_usb_dev, DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0)), 0x1209, 0x0001);
USBD_DESC_LANG_DEFINE(usb_lang);
USBD_DESC_MANUFACTURER_DEFINE(usb_vendor, "Lierda");
USBD_DESC_PRODUCT_DEFINE(usb_product, "BADGE CAT1 Log");
USBD_DESC_SERIAL_NUMBER_DEFINE(usb_serial);
USBD_DESC_CONFIG_DEFINE(usb_desc, "CDC ACM FS");
USBD_CONFIGURATION_DEFINE(usb_config, 0, 50, &usb_desc);

static struct usb_history history;
static struct usb_reader reader;
static struct k_spinlock lock;
static bool configured, dtr, suspended;
static int64_t open_after;
static K_SEM_DEFINE(wake, 0, 1);

static bool ready_locked(void)
{
    return configured && dtr && !suspended;
}

/* 日志路径只写 RAM。USB 未接、打开晚或主机读得慢均不等待传输。 */
static int append(uint8_t *data, size_t len, void *ctx)
{
    ARG_UNUSED(ctx);
    usb_history_append(&history, data, len);
    return (int)len;
}

static uint8_t scratch[128];
LOG_OUTPUT_DEFINE(usb_output, append, scratch, sizeof(scratch));

static void capture(const struct log_backend *const backend, union log_msg_generic *msg)
{
    ARG_UNUSED(backend);
    const k_spinlock_key_t key = k_spin_lock(&lock);

    log_output_msg_process(&usb_output, &msg->log, LOG_OUTPUT_FLAG_LEVEL |
                           LOG_OUTPUT_FLAG_TIMESTAMP | LOG_OUTPUT_FLAG_FORMAT_TIMESTAMP);
    bool notify = ready_locked();
    k_spin_unlock(&lock, key);
    if (notify) {
        k_sem_give(&wake);
    }
}

static void on_panic(const struct log_backend *const backend)
{
    /* 故障路径不等待 USB。 */
    log_backend_deactivate(backend);
}

static const struct log_backend_api usb_backend_api = {
    .process = capture,
    .panic = on_panic,
};
LOG_BACKEND_DEFINE(badge_usb_backend, usb_backend_api, true);

/* CDC 的 FIFO 接口只能在驱动回调内调用。每次最多搬运两个全速包。 */
static void serial_irq(const struct device *port, void *context)
{
    ARG_UNUSED(context);
    if (!uart_irq_update(port) || !uart_irq_tx_ready(port)) {
        return;
    }
    const k_spinlock_key_t key = k_spin_lock(&lock);
    size_t len;
    const uint8_t *data = ready_locked() && k_uptime_get() >= open_after ?
                          usb_history_peek(&history, &reader, &len) : NULL;

    if (!data) {
        uart_irq_tx_disable(port);
    } else {
        int n = uart_fifo_fill(port, data, MIN(len, 128U));

        if (n > 0) {
            usb_history_consume(&reader, (size_t)n);
        } else if (n < 0) {
            uart_irq_tx_disable(port);
        }
    }
    k_spin_unlock(&lock, key);
}

static void usb_message(struct usbd_context *usb, const struct usbd_msg *msg)
{
    if (msg->type == USBD_MSG_VBUS_READY) {
        int err = usbd_enable(usb);

        if (err && err != -EALREADY) {
            LOG_ERR("USB enable failed: %d", err);
        }
        return;
    }

    uint32_t state = 0;
    if (msg->type == USBD_MSG_CDC_ACM_CONTROL_LINE_STATE &&
        (msg->dev != serial || uart_line_ctrl_get(serial, UART_LINE_CTRL_DTR, &state))) {
        return;
    }
    const k_spinlock_key_t key = k_spin_lock(&lock);
    bool opened = configured && dtr;

    switch (msg->type) {
    case USBD_MSG_VBUS_REMOVED:
    case USBD_MSG_RESET:
    case USBD_MSG_UDC_ERROR:
    case USBD_MSG_STACK_ERROR:
        configured = dtr = suspended = false;
        break;
    case USBD_MSG_CONFIGURATION:
        configured = msg->status != 0;
        if (!configured) {
            dtr = false;
        }
        break;
    case USBD_MSG_CDC_ACM_CONTROL_LINE_STATE:
        dtr = state != 0;
        break;
    case USBD_MSG_SUSPEND:
        suspended = true;
        break;
    case USBD_MSG_RESUME:
        suspended = false;
        break;
    default:
        break;
    }
    if (!opened && configured && dtr) {
        /* 只在新开串口时回放，挂起恢复沿用读游标。避开终端开口时清空接收区。 */
        reader = (struct usb_reader){0};
        open_after = k_uptime_get() + 200;
    }
    bool ready = ready_locked();
    if (!ready) {
        uart_irq_tx_disable(serial);
    }
    k_spin_unlock(&lock, key);
    if (ready) {
        k_sem_give(&wake);
    }
    if (msg->type == USBD_MSG_VBUS_REMOVED) {
        (void)usbd_disable(usb);
    }
}

static int start_usb(void)
{
    if (!device_is_ready(serial)) {
        return -ENODEV;
    }
    int err = uart_irq_callback_user_data_set(serial, serial_irq, NULL);
    struct usbd_desc_node *const descriptors[] = {
        &usb_lang, &usb_vendor, &usb_product, &usb_serial,
    };

    for (size_t i = 0; !err && i < ARRAY_SIZE(descriptors); ++i) {
        err = usbd_add_descriptor(&badge_usb_dev, descriptors[i]);
    }
    if (!err) {
        err = usbd_add_configuration(&badge_usb_dev, USBD_SPEED_FS, &usb_config);
    }
    if (!err) {
        err = usbd_register_class(&badge_usb_dev, "cdc_acm_0", USBD_SPEED_FS, 1);
    }
    if (!err) {
        usbd_device_set_code_triple(&badge_usb_dev, USBD_SPEED_FS, USB_BCC_MISCELLANEOUS, 2, 1);
        usbd_self_powered(&badge_usb_dev, false);
        err = usbd_msg_register_cb(&badge_usb_dev, usb_message);
    }
    if (!err) {
        err = usbd_init(&badge_usb_dev);
    }
    if (!err && !usbd_can_detect_vbus(&badge_usb_dev)) {
        err = usbd_enable(&badge_usb_dev);
    }
    return err;
}

static void usb_task(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    int err = start_usb();

    if (err) {
        LOG_ERR("USB logger init failed: %d", err);
        return;
    }
    LOG_INF("CON1 CDC initialized; DTR=1 enables boot replay");
    for (;;) {
        k_sem_take(&wake, K_FOREVER);
        const k_spinlock_key_t key = k_spin_lock(&lock);
        bool ready = ready_locked();
        int64_t delay = open_after - k_uptime_get();
        k_spin_unlock(&lock, key);

        if (ready && delay > 0) {
            k_sleep(K_MSEC(delay));
            k_sem_give(&wake);
        } else if (ready) {
            uart_irq_tx_enable(serial);
        }
    }
}

K_THREAD_DEFINE(usb_logger, 3072, usb_task, NULL, NULL, NULL, K_LOWEST_APPLICATION_THREAD_PRIO, 0, 0);
