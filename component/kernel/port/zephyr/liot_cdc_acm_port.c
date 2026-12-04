/* SPDX-License-Identifier: Apache-2.0 */
#include "liot_cdc_acm_port.h"
#include <errno.h>
#include <limits.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/ring_buffer.h>
#include <zephyr/usb/usbd.h>

BUILD_ASSERT(!IS_ENABLED(CONFIG_USBD_CDC_ACM_WORKQUEUE),
             "CDC callbacks and USB messages must share the system workqueue");
BUILD_ASSERT(IS_ENABLED(CONFIG_USBD_MSG_DEFERRED_MODE), "USB messages need thread context");
BUILD_ASSERT(IS_ENABLED(CONFIG_USBD_CDC_ACM_LOG_LEVEL_OFF),
             "CDC internals must not generate logs for every log transmission");
BUILD_ASSERT(!IS_ENABLED(CONFIG_CDC_ACM_SERIAL_INITIALIZE_AT_BOOT),
             "CDC ACM port owns USB initialization; disable the boot helper");
BUILD_ASSERT(DT_NUM_INST_STATUS_OKAY(zephyr_cdc_acm_uart) == 1,
             "CDC ACM owns one dedicated USB CDC instance/controller");
static const struct device *const liot_cdc_acm_port_uart =
    DEVICE_DT_GET(DT_ALIAS(liot_cdc_acm_uart));
BUILD_ASSERT(DT_NODE_HAS_COMPAT(DT_ALIAS(liot_cdc_acm_uart), zephyr_cdc_acm_uart),
             "liot-cdc-acm-uart must refer to a dedicated CDC ACM instance");
USBD_DEVICE_DEFINE(liot_cdc_acm_port_usb, DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0)),
                   CONFIG_OPENSDK_CDC_ACM_USB_VID, CONFIG_OPENSDK_CDC_ACM_USB_PID);
USBD_DESC_LANG_DEFINE(liot_cdc_acm_port_lang);
USBD_DESC_MANUFACTURER_DEFINE(liot_cdc_acm_port_manufacturer, "Lierda");
USBD_DESC_PRODUCT_DEFINE(liot_cdc_acm_port_product, CONFIG_OPENSDK_CDC_ACM_USB_PRODUCT);
USBD_DESC_SERIAL_NUMBER_DEFINE(liot_cdc_acm_port_serial);
USBD_DESC_CONFIG_DEFINE(liot_cdc_acm_port_fs_desc, "CDC ACM FS");
USBD_DESC_CONFIG_DEFINE(liot_cdc_acm_port_hs_desc, "CDC ACM HS");
USBD_CONFIGURATION_DEFINE(liot_cdc_acm_port_fs_config, 0, 50, &liot_cdc_acm_port_fs_desc);
USBD_CONFIGURATION_DEFINE(liot_cdc_acm_port_hs_config, 0, 50, &liot_cdc_acm_port_hs_desc);
K_MUTEX_DEFINE(liot_cdc_acm_port_service_mutex);
K_MUTEX_DEFINE(liot_cdc_acm_port_writer_mutex);
K_SEM_DEFINE(liot_cdc_acm_port_worker_wake, 0, 1);
K_SEM_DEFINE(liot_cdc_acm_port_tx_done, 0, 1);
static struct k_spinlock liot_cdc_acm_port_tx_lock;
static struct k_spinlock liot_cdc_acm_port_rx_lock;
RING_BUF_DECLARE(liot_cdc_acm_port_rx_ring, CONFIG_OPENSDK_CDC_ACM_RX_BUFFER_SIZE);
static atomic_t liot_cdc_acm_port_rx_received;
static atomic_t liot_cdc_acm_port_rx_dropped;
static atomic_t liot_cdc_acm_port_configured, liot_cdc_acm_port_opened, liot_cdc_acm_port_suspended,
    liot_cdc_acm_port_generation;
static atomic_t liot_cdc_acm_port_usb_started;
static bool liot_cdc_acm_port_usb_attempted;
static bool (*liot_cdc_acm_port_pump_function)(void);
static struct
{
    const uint8_t *data;
    size_t size, accepted;
    uint32_t generation;
    bool active;
    int error;
} liot_cdc_acm_port_tx;

bool liot_cdc_acm_port_in_isr(void)
{
    return k_is_in_isr();
}
int liot_cdc_acm_port_lock(void)
{
    if (k_is_in_isr())
    {
        return -EWOULDBLOCK;
    }
    return k_mutex_lock(&liot_cdc_acm_port_service_mutex, K_NO_WAIT) ? -EBUSY : 0;
}
void liot_cdc_acm_port_unlock(void)
{
    k_mutex_unlock(&liot_cdc_acm_port_service_mutex);
}
uint64_t liot_cdc_acm_port_uptime_ms(void)
{
    return (uint64_t)k_uptime_get();
}
void liot_cdc_acm_port_sleep_ms(uint32_t ms)
{
    k_msleep(ms);
}
void liot_cdc_acm_port_wake(void)
{
    k_sem_give(&liot_cdc_acm_port_worker_wake);
}
static void liot_cdc_acm_port_worker_entry(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    for (;;)
    {
        if (!liot_cdc_acm_port_pump_function())
        {
            k_sem_take(&liot_cdc_acm_port_worker_wake, K_MSEC(20));
        }
    }
}
K_THREAD_DEFINE(liot_cdc_acm_port_worker_thread, CONFIG_OPENSDK_CDC_ACM_WORKER_STACK_SIZE,
                liot_cdc_acm_port_worker_entry, NULL, NULL, NULL, 8, 0, SYS_FOREVER_MS);
int liot_cdc_acm_port_worker_start(bool (*pump)(void))
{
    if (!pump || liot_cdc_acm_port_pump_function)
    {
        return -EINVAL;
    }
    liot_cdc_acm_port_pump_function = pump;
    k_thread_start(liot_cdc_acm_port_worker_thread);
    return 0;
}
bool liot_cdc_acm_port_ready(void)
{
    return atomic_get(&liot_cdc_acm_port_usb_started) &&
           atomic_get(&liot_cdc_acm_port_configured) && atomic_get(&liot_cdc_acm_port_opened) &&
           !atomic_get(&liot_cdc_acm_port_suspended);
}
/* USB messages and CDC callbacks share the system workqueue. */
static void liot_cdc_acm_port_reset_rx(void)
{
    uart_irq_rx_disable(liot_cdc_acm_port_uart);
    k_spinlock_key_t key = k_spin_lock(&liot_cdc_acm_port_rx_lock);
    uint32_t pending = ring_buf_size_get(&liot_cdc_acm_port_rx_ring);
    ring_buf_reset(&liot_cdc_acm_port_rx_ring);
    k_spin_unlock(&liot_cdc_acm_port_rx_lock, key);
    atomic_add(&liot_cdc_acm_port_rx_dropped, pending);
    uint8_t discarded;
    for (unsigned i = 0; i < DT_PROP(DT_ALIAS(liot_cdc_acm_uart), rx_fifo_size); ++i)
    {
        if (uart_poll_in(liot_cdc_acm_port_uart, &discarded))
        {
            break;
        }
        atomic_inc(&liot_cdc_acm_port_rx_dropped);
    }
}

static void liot_cdc_acm_port_abort_request(int error)
{
    k_spinlock_key_t key = k_spin_lock(&liot_cdc_acm_port_tx_lock);
    if (liot_cdc_acm_port_tx.active)
    {
        uart_irq_tx_disable(liot_cdc_acm_port_uart);
        liot_cdc_acm_port_tx.active = false;
        liot_cdc_acm_port_tx.error = error;
        k_sem_give(&liot_cdc_acm_port_tx_done);
    }
    k_spin_unlock(&liot_cdc_acm_port_tx_lock, key);
}
static void liot_cdc_acm_port_invalidate_link(void)
{
    atomic_clear(&liot_cdc_acm_port_configured);
    atomic_clear(&liot_cdc_acm_port_opened);
    atomic_inc(&liot_cdc_acm_port_generation);
    liot_cdc_acm_port_abort_request(-ENOTCONN);
    liot_cdc_acm_port_reset_rx();
}
static void liot_cdc_acm_port_usb_message(struct usbd_context *ctx, const struct usbd_msg *msg)
{
    int rc;
    switch (msg->type)
    {
    case USBD_MSG_VBUS_READY:
        rc = usbd_enable(ctx);
        if (rc && rc != -EALREADY)
        {
            liot_cdc_acm_port_invalidate_link();
        }
        break;
    case USBD_MSG_VBUS_REMOVED:
        liot_cdc_acm_port_invalidate_link();
        (void)usbd_disable(ctx);
        break;
    case USBD_MSG_RESET:
        liot_cdc_acm_port_invalidate_link();
        atomic_clear(&liot_cdc_acm_port_suspended);
        break;
    case USBD_MSG_CONFIGURATION:
        if (msg->status)
        {
            atomic_set(&liot_cdc_acm_port_configured, 1);
        }
        else
        {
            liot_cdc_acm_port_invalidate_link();
        }
        break;
    case USBD_MSG_SUSPEND:
        atomic_set(&liot_cdc_acm_port_suspended, 1);
        liot_cdc_acm_port_abort_request(-EAGAIN);
        break;
    case USBD_MSG_RESUME:
        atomic_clear(&liot_cdc_acm_port_suspended);
        break;
    case USBD_MSG_CDC_ACM_CONTROL_LINE_STATE:
    {
        uint32_t dtr = 0;
        if (msg->dev != liot_cdc_acm_port_uart)
        {
            break;
        }
        rc = uart_line_ctrl_get(liot_cdc_acm_port_uart, UART_LINE_CTRL_DTR, &dtr);
        bool opened = !rc && dtr != 0;
        if (opened != (atomic_get(&liot_cdc_acm_port_opened) != 0))
        {
            /* RTS-only updates must not discard an active RX session. */
            liot_cdc_acm_port_reset_rx();
            atomic_inc(&liot_cdc_acm_port_generation);
        }
        atomic_set(&liot_cdc_acm_port_opened, opened);
        if (!opened)
        {
            liot_cdc_acm_port_abort_request(-ENOTCONN);
        }
        break;
    }
    case USBD_MSG_UDC_ERROR:
    case USBD_MSG_STACK_ERROR:
        liot_cdc_acm_port_invalidate_link();
        break;
    default:
        break;
    }
    if (liot_cdc_acm_port_ready())
    {
        uart_irq_rx_enable(liot_cdc_acm_port_uart);
    }
    else
    {
        uart_irq_rx_disable(liot_cdc_acm_port_uart);
    }
    liot_cdc_acm_port_wake();
}
static void liot_cdc_acm_port_uart_callback(const struct device *dev, void *user)
{
    ARG_UNUSED(user);
    if (!uart_irq_update(dev))
    {
        return;
    }
    if (uart_irq_rx_ready(dev))
    {
        uint8_t buffer[64];
        int received = uart_fifo_read(dev, buffer, sizeof(buffer));
        if (received > 0)
        {
            uint32_t kept = 0;
            if (liot_cdc_acm_port_ready())
            {
                k_spinlock_key_t rx_key = k_spin_lock(&liot_cdc_acm_port_rx_lock);
                kept = ring_buf_put(&liot_cdc_acm_port_rx_ring, buffer, received);
                k_spin_unlock(&liot_cdc_acm_port_rx_lock, rx_key);
            }
            atomic_add(&liot_cdc_acm_port_rx_received, kept);
            atomic_add(&liot_cdc_acm_port_rx_dropped, received - kept);
        }
    }
    k_spinlock_key_t key = k_spin_lock(&liot_cdc_acm_port_tx_lock);
    if (!liot_cdc_acm_port_tx.active)
    {
        uart_irq_tx_disable(dev);
        goto out;
    }
    if (!liot_cdc_acm_port_ready() ||
        liot_cdc_acm_port_tx.generation != (uint32_t)atomic_get(&liot_cdc_acm_port_generation))
    {
        liot_cdc_acm_port_tx.error = -ENOTCONN;
        goto finish;
    }
    if (uart_irq_tx_ready(dev))
    {
        int n = uart_fifo_fill(dev, liot_cdc_acm_port_tx.data + liot_cdc_acm_port_tx.accepted,
                               liot_cdc_acm_port_tx.size - liot_cdc_acm_port_tx.accepted);
        if (n < 0)
        {
            liot_cdc_acm_port_tx.error = n;
            goto finish;
        }
        if ((size_t)n > liot_cdc_acm_port_tx.size - liot_cdc_acm_port_tx.accepted)
        {
            liot_cdc_acm_port_tx.error = -EIO;
            goto finish;
        }
        liot_cdc_acm_port_tx.accepted += n;
        if (liot_cdc_acm_port_tx.accepted == liot_cdc_acm_port_tx.size)
        {
            goto finish;
        }
    }
    goto out;
finish:
    uart_irq_tx_disable(dev);
    liot_cdc_acm_port_tx.active = false;
    k_sem_give(&liot_cdc_acm_port_tx_done);
out:
    k_spin_unlock(&liot_cdc_acm_port_tx_lock, key);
}
int liot_cdc_acm_port_init(void)
{
    if (liot_cdc_acm_port_usb_attempted)
    {
        return atomic_get(&liot_cdc_acm_port_usb_started) ? 0 : -EIO;
    }
    liot_cdc_acm_port_usb_attempted = true;
    if (!device_is_ready(liot_cdc_acm_port_uart))
    {
        return -ENODEV;
    }
    int rc = uart_irq_callback_user_data_set(liot_cdc_acm_port_uart,
                                             liot_cdc_acm_port_uart_callback, NULL);
    if (rc)
    {
        return rc;
    }
    rc = usbd_add_descriptor(&liot_cdc_acm_port_usb, &liot_cdc_acm_port_lang);
    if (!rc)
    {
        rc = usbd_add_descriptor(&liot_cdc_acm_port_usb, &liot_cdc_acm_port_manufacturer);
    }
    if (!rc)
    {
        rc = usbd_add_descriptor(&liot_cdc_acm_port_usb, &liot_cdc_acm_port_product);
    }
    if (!rc)
    {
        rc = usbd_add_descriptor(&liot_cdc_acm_port_usb, &liot_cdc_acm_port_serial);
    }
    if (rc)
    {
        return rc;
    }
    if (USBD_SUPPORTS_HIGH_SPEED && usbd_caps_speed(&liot_cdc_acm_port_usb) == USBD_SPEED_HS)
    {
        rc = usbd_add_configuration(&liot_cdc_acm_port_usb, USBD_SPEED_HS,
                                    &liot_cdc_acm_port_hs_config);
        if (!rc)
        {
            rc = usbd_register_class(&liot_cdc_acm_port_usb, "cdc_acm_0", USBD_SPEED_HS, 1);
        }
        if (rc)
        {
            return rc;
        }
        usbd_device_set_code_triple(&liot_cdc_acm_port_usb, USBD_SPEED_HS, USB_BCC_MISCELLANEOUS, 2,
                                    1);
    }
    rc =
        usbd_add_configuration(&liot_cdc_acm_port_usb, USBD_SPEED_FS, &liot_cdc_acm_port_fs_config);
    if (!rc)
    {
        rc = usbd_register_class(&liot_cdc_acm_port_usb, "cdc_acm_0", USBD_SPEED_FS, 1);
    }
    if (rc)
    {
        return rc;
    }
    usbd_device_set_code_triple(&liot_cdc_acm_port_usb, USBD_SPEED_FS, USB_BCC_MISCELLANEOUS, 2, 1);
    usbd_self_powered(&liot_cdc_acm_port_usb, false);
    rc = usbd_msg_register_cb(&liot_cdc_acm_port_usb, liot_cdc_acm_port_usb_message);
    if (!rc)
    {
        rc = usbd_init(&liot_cdc_acm_port_usb);
    }
    if (rc)
    {
        return rc;
    }
    if (!usbd_can_detect_vbus(&liot_cdc_acm_port_usb))
    {
        rc = usbd_enable(&liot_cdc_acm_port_usb);
        if (rc)
        {
            (void)usbd_shutdown(&liot_cdc_acm_port_usb);
            return rc;
        }
    }
    atomic_set(&liot_cdc_acm_port_usb_started, 1);
    return 0;
}
int liot_cdc_acm_port_write(const void *data, size_t size, size_t *accepted, uint32_t timeout_ms)
{
    if (!accepted)
    {
        return -EINVAL;
    }
    *accepted = 0;
    if (k_is_in_isr())
    {
        return -EWOULDBLOCK;
    }
    if (!data || !size || size > INT_MAX)
    {
        return -EINVAL;
    }
    if (!liot_cdc_acm_port_ready())
    {
        return -ENOTCONN;
    }
    if (!timeout_ms)
    {
        return -EAGAIN;
    }
    if (k_mutex_lock(&liot_cdc_acm_port_writer_mutex, K_NO_WAIT))
    {
        return -EBUSY;
    }
    uint64_t start = liot_cdc_acm_port_uptime_ms();
    k_sem_reset(&liot_cdc_acm_port_tx_done);
    k_spinlock_key_t key = k_spin_lock(&liot_cdc_acm_port_tx_lock);
    liot_cdc_acm_port_tx.data = data;
    liot_cdc_acm_port_tx.size = size;
    liot_cdc_acm_port_tx.accepted = 0;
    liot_cdc_acm_port_tx.error = 0;
    liot_cdc_acm_port_tx.generation = (uint32_t)atomic_get(&liot_cdc_acm_port_generation);
    liot_cdc_acm_port_tx.active = true;
    k_spin_unlock(&liot_cdc_acm_port_tx_lock, key);
    uart_irq_tx_enable(liot_cdc_acm_port_uart);
    for (;;)
    {
        uint64_t elapsed = liot_cdc_acm_port_uptime_ms() - start;
        if (elapsed >= timeout_ms)
        {
            liot_cdc_acm_port_abort_request(-ETIMEDOUT);
            break;
        }
        if (!k_sem_take(&liot_cdc_acm_port_tx_done,
                        K_MSEC(MIN((uint64_t)20, timeout_ms - elapsed))))
        {
            break;
        }
        if (!liot_cdc_acm_port_ready())
        {
            liot_cdc_acm_port_abort_request(-ENOTCONN);
            break;
        }
    }
    key = k_spin_lock(&liot_cdc_acm_port_tx_lock);
    *accepted = liot_cdc_acm_port_tx.accepted;
    int rc = liot_cdc_acm_port_tx.error;
    liot_cdc_acm_port_tx.data = NULL;
    k_spin_unlock(&liot_cdc_acm_port_tx_lock, key);
    k_mutex_unlock(&liot_cdc_acm_port_writer_mutex);
    return rc;
}

int liot_cdc_acm_port_read(void *data, size_t capacity, size_t *received)
{
    if (!received)
    {
        return -EINVAL;
    }
    *received = 0;
    if (k_is_in_isr())
    {
        return -EWOULDBLOCK;
    }
    if (!data || !capacity)
    {
        return -EINVAL;
    }
    k_spinlock_key_t key = k_spin_lock(&liot_cdc_acm_port_rx_lock);
    *received = ring_buf_get(&liot_cdc_acm_port_rx_ring, data,
                             MIN(capacity, (size_t)CONFIG_OPENSDK_CDC_ACM_RX_BUFFER_SIZE));
    k_spin_unlock(&liot_cdc_acm_port_rx_lock, key);
    return *received ? 0 : -EAGAIN;
}

void liot_cdc_acm_port_get_rx_stats(uint32_t *received, uint32_t *dropped)
{
    *received = (uint32_t)atomic_get(&liot_cdc_acm_port_rx_received);
    *dropped = (uint32_t)atomic_get(&liot_cdc_acm_port_rx_dropped);
}
