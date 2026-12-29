#include "liot_gnss_port.h"
#include <errno.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/pm/device_runtime.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/ring_buffer.h>
#include <hal/nrf_uarte.h>

static const struct device *const uart = DEVICE_DT_GET(DT_ALIAS(liot_gnss));
RING_BUF_DECLARE(liot_gnss_port_rx_ring, 512);
static atomic_t overruns;
static bool opened;
static liot_gnss_rx_sink capture;

static void receive(const struct device *dev, void *user)
{
    ARG_UNUSED(user);
    uint8_t data[16];
    while (uart_irq_update(dev) > 0 && uart_irq_rx_ready(dev) > 0) {
        int n = uart_fifo_read(dev, data, sizeof(data));
        if (n <= 0) break;
        if (capture) capture(data, n);
        else if (ring_buf_put(&liot_gnss_port_rx_ring, data, n) != (uint32_t)n) atomic_inc(&overruns);
    }
}

void liot_gnss_port_close(void)
{
    if (!opened) return;
    uart_irq_rx_disable(uart);
    (void)uart_irq_callback_user_data_set(uart, NULL, NULL);
    capture = NULL;
    (void)pm_device_runtime_put(uart);
    opened = false;
}

int liot_gnss_port_open(uint32_t baud)
{
    return liot_gnss_port_capture(baud, NULL);
}

int liot_gnss_port_capture(uint32_t baud, liot_gnss_rx_sink sink)
{
    const struct uart_config config = {
        .baudrate = baud, .data_bits = UART_CFG_DATA_BITS_8,
        .parity = UART_CFG_PARITY_NONE, .stop_bits = UART_CFG_STOP_BITS_1,
        .flow_ctrl = UART_CFG_FLOW_CTRL_NONE
    };
    liot_gnss_port_close();
    if (!device_is_ready(uart)) return -ENODEV;
    int rc = pm_device_runtime_get(uart);
    if (rc < 0) return rc;
    rc = uart_configure(uart, &config);
    if (!rc) rc = uart_irq_callback_user_data_set(uart, receive, NULL);
    if (rc) {
        (void)pm_device_runtime_put(uart);
        return rc;
    }
    ring_buf_reset(&liot_gnss_port_rx_ring);
    atomic_clear(&overruns);
    opened = true;
    capture = sink;
    uart_irq_rx_enable(uart);
    return 0;
}

size_t liot_gnss_port_read(uint8_t *data, size_t size)
{
    return ring_buf_get(&liot_gnss_port_rx_ring, data, size);
}

bool liot_gnss_port_tx_enabled(void)
{
    /* Check the active pinctrl mapping after runtime PM has resumed UARTE. */
    const NRF_UARTE_Type *regs = (const NRF_UARTE_Type *)DT_REG_ADDR(DT_ALIAS(liot_gnss));
    return opened && !(nrf_uarte_tx_pin_get(regs) & UARTE_PSEL_TXD_CONNECT_Msk);
}

int liot_gnss_port_write(const uint8_t *data, size_t size)
{
    if (!opened) return -ENODEV;
    if (!liot_gnss_port_tx_enabled()) return -ENOTSUP;
    for (size_t i = 0; i < size; ++i) uart_poll_out(uart, data[i]);
    return 0;
}

uint32_t liot_gnss_port_overruns(void)
{
    return atomic_get(&overruns);
}
