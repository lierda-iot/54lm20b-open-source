/* SPDX-License-Identifier: Apache-2.0 */
#include <errno.h>
#include <string.h>
#include <hal/nrf_gpio.h>
#include <hal/nrf_twim.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/i2s.h>
#include <zephyr/drivers/regulator.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>
#include "liot_codec_port.h"

LOG_MODULE_REGISTER(liot_codec_port, LOG_LEVEL_INF);

BUILD_ASSERT(DT_NODE_HAS_STATUS(LIOT_CODEC_PORT_I2C_NODE, okay), "Codec I2C disabled");
BUILD_ASSERT(DT_NODE_HAS_STATUS(LIOT_CODEC_PORT_AUDIO_NODE, okay), "Codec audio disabled");
BUILD_ASSERT(DT_NODE_HAS_STATUS(LIOT_CODEC_PORT_DEVICE_NODE, okay), "Codec node disabled");
BUILD_ASSERT(DT_NODE_HAS_STATUS(LIOT_CODEC_PORT_POWER_NODE, okay), "Codec power disabled");
BUILD_ASSERT(DT_SAME_NODE(DT_PARENT(LIOT_CODEC_PORT_DEVICE_NODE), LIOT_CODEC_PORT_I2C_NODE),
             "Codec must be on the configured I2C bus");
BUILD_ASSERT(LIOT_CODEC_PORT_ADDRESS_7BIT < 128, "Codec requires a 7-bit I2C address");
/* PCLK starts synchronously. ACLK needs an explicit ready notification that
 * the I2S API does not expose; do not assume its asynchronous request is done. */
BUILD_ASSERT(DT_ENUM_IDX(LIOT_CODEC_PORT_AUDIO_NODE, mck_clock_source) == 0 &&
             DT_ENUM_IDX(LIOT_CODEC_PORT_AUDIO_NODE, sck_clock_source) == 0,
             "Codec transport currently requires PCLK for MCLK and BCLK");
BUILD_ASSERT(CONFIG_I2S_NRF_TDM_TX_BLOCK_COUNT >= 4 &&
             CONFIG_I2S_NRF_TDM_RX_BLOCK_COUNT >= 4, "Codec needs TDM queue depths >= 4");

/* Fixed 16-bit stereo PCM. DMA always owns private, word-aligned slabs.
 * Software queues decouple application calls from the clock pump. */
#define BLOCK 1024U
#define BLOCKS 8U
#define QUEUED 8U
K_MEM_SLAB_DEFINE(tx_dma, BLOCK, BLOCKS, 4);
K_MEM_SLAB_DEFINE(rx_dma, BLOCK, BLOCKS, 4);
struct pcm_block { size_t size; uint8_t data[BLOCK]; };
#ifdef CONFIG_OPENSDK_CODEC_EXTERNAL_PCM
BUILD_ASSERT(sizeof(((struct liot_codec_pcm_storage *)0)->tx) == sizeof(struct pcm_block) * QUEUED);
static struct k_msgq tx_pcm, rx_pcm;
static bool queues_initialized;
#else
K_MSGQ_DEFINE(tx_pcm, sizeof(struct pcm_block), QUEUED, 4);
K_MSGQ_DEFINE(rx_pcm, sizeof(struct pcm_block), QUEUED, 4);
#endif
K_MUTEX_DEFINE(lifecycle);
K_MUTEX_DEFINE(pump_lock);
K_MUTEX_DEFINE(tx_call);
K_MUTEX_DEFINE(rx_call);
K_SEM_DEFINE(pump_wake, 0, 1);

static const struct device *const bus = DEVICE_DT_GET(LIOT_CODEC_PORT_I2C_NODE);
static const struct device *const audio = DEVICE_DT_GET(LIOT_CODEC_PORT_AUDIO_NODE);
static const struct device *const power = DEVICE_DT_GET(LIOT_CODEC_PORT_POWER_NODE);
static bool initialized, powered, configured, running, stopping;
static liot_codec_config_t config;
static enum i2s_dir direction;
static int stream_error;
static uint32_t tx_submitted_bytes, tx_submitted_blocks;
static uint32_t rx_received_bytes, rx_received_blocks;
static struct pcm_block rx_pending;
static size_t rx_offset;
static struct pcm_block tx_pending;
static size_t tx_offset;

static void log_i2c_pin(const char *signal, uint32_t pin)
{
    if (!nrf_gpio_pin_present_check(pin)) {
        LOG_ERR("I2C %s PSEL=0x%08x: disconnected or invalid", signal, pin);
        return;
    }
    uint32_t index = pin;
    NRF_GPIO_Type *gpio = nrf_gpio_pin_port_decode(&index);
    uint32_t level = nrf_gpio_pin_read(pin);
    uint32_t cnf = gpio->PIN_CNF[index];
    LOG_INF("I2C %s: P%u.%02u level=%u PIN_CNF=0x%08x",
            signal, (unsigned)(pin >> 5), (unsigned)index, level, cnf);
}

static void log_i2c_state(const char *stage)
{
    /* Read only; do not override the TWIM driver's pinctrl or recover the bus.
     * After a timeout, the SDK has already attempted bus recovery, so that
     * snapshot cannot reconstruct the events of the original transfer. */
    const NRF_TWIM_Type *twim =
        (const NRF_TWIM_Type *)DT_REG_ADDR(LIOT_CODEC_PORT_I2C_NODE);
    uint32_t scl = nrf_twim_scl_pin_get(twim);
    uint32_t sda = nrf_twim_sda_pin_get(twim);
    LOG_INF("I2C state (%s): ENABLE=0x%08x PSEL.SCL=0x%08x PSEL.SDA=0x%08x",
            stage, twim->ENABLE, scl, sda);
#if defined(NFCT_PADCONFIG_ENABLE_Msk)
    LOG_INF("NFCT.PADCONFIG=0x%08x (bit 0: 0=GPIO, 1=NFC)", NRF_NFCT->PADCONFIG);
#endif
    log_i2c_pin("SCL", scl);
    log_i2c_pin("SDA", sda);
}

static k_timeout_t timeout_value(int32_t ms)
{ return ms == -1 ? K_FOREVER : K_MSEC(ms); }
int liot_codec_port_lock(int32_t ms)
{
    if (ms < -1) return -EINVAL;
    if (k_is_in_isr()) return -EWOULDBLOCK;
    return k_mutex_lock(&lifecycle, timeout_value(ms));
}
void liot_codec_port_unlock(void) { k_mutex_unlock(&lifecycle); }
void liot_codec_port_delay_ms(uint32_t ms) { k_msleep(ms); }
int64_t liot_codec_port_uptime_ms(void) { return k_uptime_get(); }

int liot_codec_port_init(void)
{
    if (initialized) return -EBUSY;
    if (!device_is_ready(bus) || !device_is_ready(audio) || !device_is_ready(power)) {
        LOG_ERR("Codec devices not ready: I2C=%d, audio=%d, power=%d",
                device_is_ready(bus), device_is_ready(audio), device_is_ready(power));
        return -ENODEV;
    }
    LOG_INF("Codec transport: I2C=%s, address=0x%02x, audio=%s, supply=%s",
            bus->name, (unsigned)LIOT_CODEC_PORT_ADDRESS_7BIT, audio->name, power->name);
#ifdef CONFIG_OPENSDK_CODEC_EXTERNAL_PCM
    if (!queues_initialized) {
        struct liot_codec_pcm_storage *pcm = liot_codec_port_pcm_storage();
        if (!pcm) return -ENOMEM;
        k_msgq_init(&tx_pcm, (char *)pcm->tx, sizeof(struct pcm_block), QUEUED);
        k_msgq_init(&rx_pcm, (char *)pcm->rx, sizeof(struct pcm_block), QUEUED);
        queues_initialized = true;
    }
#endif
    initialized = true;
    return 0;
}
int liot_codec_port_set_power(bool enable)
{
    if (!initialized) return -ENODEV;
    if (enable == powered) return 0;
    if (!enable && (running || stopping)) return -EBUSY;
    int ret = enable ? regulator_enable(power) : regulator_disable(power);
    if (ret) LOG_ERR("Codec supply %s failed: %d", enable ? "enable" : "disable", ret);
    if (!ret) powered = enable;
    return ret;
}
int liot_codec_port_write_reg(uint8_t reg, uint8_t value)
{
    if (!initialized || !powered) return -ENODEV;
    int64_t begin = k_uptime_get();
    int ret = i2c_reg_write_byte(bus, LIOT_CODEC_PORT_ADDRESS_7BIT, reg, value);
    if (ret) {
        LOG_ERR("I2C write failed: bus=%s addr=0x%02x reg=0x%02x value=0x%02x "
                "err=%d elapsed=%u ms", bus->name, (unsigned)LIOT_CODEC_PORT_ADDRESS_7BIT,
                reg, value, ret, (unsigned)(k_uptime_get() - begin));
        log_i2c_state("after failed write / SDK recovery");
    }
    return ret;
}
int liot_codec_port_read_reg(uint8_t reg, uint8_t *value)
{
    if (!value) return -EINVAL;
    if (!initialized || !powered) return -ENODEV;
    uint8_t tmp;
    int64_t begin = k_uptime_get();
    int ret = i2c_reg_read_byte(bus, LIOT_CODEC_PORT_ADDRESS_7BIT, reg, &tmp);
    if (ret) {
        LOG_ERR("I2C read failed: bus=%s addr=0x%02x reg=0x%02x err=%d elapsed=%u ms",
                bus->name, (unsigned)LIOT_CODEC_PORT_ADDRESS_7BIT,
                reg, ret, (unsigned)(k_uptime_get() - begin));
        log_i2c_state("after failed read / SDK recovery");
    }
    if (!ret) *value = tmp;
    return ret;
}

int liot_codec_port_audio_configure(const liot_codec_config_t *c)
{
    if (!initialized || !powered) return -ENODEV;
    if (!c || !c->sample_rate_hz || c->sample_rate_hz > 48000 ||
        (c->mode != LIOT_CODEC_RECORD && c->mode != LIOT_CODEC_PLAYBACK &&
         c->mode != LIOT_CODEC_DUPLEX)) return -EINVAL;
    if (c->sample_bits != 16 || c->slot_bits != 16 || c->channels != 2 ||
        !LIOT_CODEC_PORT_MCLK_HZ || LIOT_CODEC_PORT_MCLK_HZ % c->sample_rate_hz ||
        LIOT_CODEC_PORT_MCLK_HZ / c->sample_rate_hz < 128) return -ENOTSUP;
    if (running || stopping) return -EBUSY;
    struct i2s_config i = {
        .word_size = 16, .channels = 2, .format = I2S_FMT_DATA_FORMAT_I2S,
        .options = I2S_OPT_BIT_CLK_MASTER | I2S_OPT_FRAME_CLK_MASTER,
        .frame_clk_freq = c->sample_rate_hz, .block_size = BLOCK,
        .timeout = 1,
    };
    int ret = 0;
    if (c->mode & LIOT_CODEC_PLAYBACK) {
        i.mem_slab = &tx_dma;
        ret = i2s_configure(audio, I2S_DIR_TX, &i);
    }
    if (!ret && (c->mode & LIOT_CODEC_RECORD)) {
        i.mem_slab = &rx_dma;
        ret = i2s_configure(audio, I2S_DIR_RX, &i);
    }
    if (ret) {
        LOG_ERR("Codec audio configure failed: %d", ret);
        i.frame_clk_freq = 0;
        (void)i2s_configure(audio, I2S_DIR_BOTH, &i);
        configured = false;
        return ret;
    }
    config = *c;
    direction = c->mode == LIOT_CODEC_DUPLEX ? I2S_DIR_BOTH :
                c->mode == LIOT_CODEC_RECORD ? I2S_DIR_RX : I2S_DIR_TX;
    configured = true;
    return 0;
}

/* Supply zeros on idle playback to keep the chip clocks alive. Every TX
 * block has the same duration, so duplex RX DMA sizes remain consistent.
 * Final short writes are zero-padded only inside the private DMA block. */
static int feed_tx(void)
{
    void *p;
    /* Limit outstanding blocks to three (current, next, queued), below
     * the nRF queue depth. Do not call write on a full hardware queue. */
    if (k_mem_slab_num_free_get(&tx_dma) < BLOCKS - 2) return 0;
    if (k_mem_slab_alloc(&tx_dma, &p, K_NO_WAIT)) return 0;
    memset(p, 0, BLOCK);
    size_t used = 0;
    while (used < BLOCK) {
        if (tx_offset == tx_pending.size) {
            if (k_msgq_get(&tx_pcm, &tx_pending, K_NO_WAIT)) break;
            tx_offset = 0;
        }
        size_t n = MIN(BLOCK - used, tx_pending.size - tx_offset);
        memcpy((uint8_t *)p + used, tx_pending.data + tx_offset, n);
        tx_offset += n;
        used += n;
    }
    int ret = i2s_write(audio, p, BLOCK);
    if (ret) {
        k_mem_slab_free(&tx_dma, p);
        /* Blocks already accepted from callers must never silently vanish. */
        return ret;
    }
    tx_submitted_bytes += (uint32_t)used;
    ++tx_submitted_blocks;
    return 0;
}
static void collect_rx(void)
{
    void *p;
    size_t n;
    int ret = i2s_read(audio, &p, &n);
    if (ret == -EAGAIN || ret == -EBUSY) return;
    if (ret) { stream_error = ret; return; }
    if (n > BLOCK || n % 4) {
        stream_error = -EIO;
    } else {
        struct pcm_block b = { .size = n };
        rx_received_bytes += (uint32_t)n;
        ++rx_received_blocks;
        memcpy(b.data, p, n);
        /* Preserve queued audio and report overflow, never conceal a gap. */
        if (k_msgq_put(&rx_pcm, &b, K_NO_WAIT)) stream_error = -EOVERFLOW;
    }
    k_mem_slab_free(&rx_dma, p);
}
static void pump(void *a, void *b, void *c)
{
    ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(c);
    for (;;) {
        k_sem_take(&pump_wake, K_FOREVER);
        for (;;) {
            k_mutex_lock(&pump_lock, K_FOREVER);
            if (!running) {
                k_mutex_unlock(&pump_lock);
                break;
            }
            /* Keep draining RX even after an overflow to avoid slab starvation. */
            if (config.mode & LIOT_CODEC_RECORD) collect_rx();
            if (config.mode & LIOT_CODEC_PLAYBACK) {
                int ret = feed_tx();
                if (ret) stream_error = ret;
            }
            k_mutex_unlock(&pump_lock);
            k_msleep(1);
        }
    }
}
K_THREAD_DEFINE(codec_pump, 4096, pump, NULL, NULL, NULL, 3, 0, 0);

int liot_codec_port_audio_start(void)
{
    if (!initialized || !powered || !configured) return -ENODEV;
    k_mutex_lock(&pump_lock, K_FOREVER);
    int ret = 0;
    if (running) goto out;
    if (stopping) { ret = -EBUSY; goto out; }
    k_msgq_purge(&tx_pcm);
    k_msgq_purge(&rx_pcm);
    rx_offset = rx_pending.size = 0;
    tx_offset = tx_pending.size = 0;
    stream_error = 0;
    tx_submitted_bytes = tx_submitted_blocks = 0;
    rx_received_bytes = rx_received_blocks = 0;
    /* Prime two blocks before START. Application PCM is never required. */
    if (config.mode & LIOT_CODEC_PLAYBACK) {
        ret = feed_tx();
        if (!ret) ret = feed_tx();
    }
    if (!ret) ret = i2s_trigger(audio, direction, I2S_TRIGGER_START);
    if (!ret) { running = true; k_sem_give(&pump_wake); }
    else {
        LOG_ERR("Codec audio start failed: %d", ret);
        (void)i2s_trigger(audio, direction, I2S_TRIGGER_DROP);
        stopping = true; /* Stop must verify all DMA blocks have returned. */
    }
out:
    k_mutex_unlock(&pump_lock);
    if (!ret) log_i2c_state("audio started, before codec registers");
    return ret;
}

int liot_codec_port_audio_stop(void)
{
    k_mutex_lock(&pump_lock, K_FOREVER);
    if (!configured) { k_mutex_unlock(&pump_lock); return 0; }
    running = false;
    int ret = i2s_trigger(audio, direction, I2S_TRIGGER_DROP);
    if (ret) { stopping = true; k_mutex_unlock(&pump_lock); return ret; }
    stopping = true;
    k_msgq_purge(&tx_pcm);
    k_msgq_purge(&rx_pcm);
    rx_offset = rx_pending.size = 0;
    tx_offset = tx_pending.size = 0;
    /* nRF TDM DROP returns before the STOPPED/ABORTED ISR frees DMA.
     * Do not reuse slabs, disable supply or reconfigure before reclamation. */
    int64_t end = k_uptime_get() + 100;
    while (k_mem_slab_num_free_get(&tx_dma) != BLOCKS ||
           k_mem_slab_num_free_get(&rx_dma) != BLOCKS) {
        if (config.mode & LIOT_CODEC_RECORD) {
            void *p;
            size_t n;
            if (!i2s_read(audio, &p, &n)) k_mem_slab_free(&rx_dma, p);
        }
        if (k_uptime_get() >= end) {
            LOG_ERR("Codec audio stop timed out: TX free=%u/%u, RX free=%u/%u",
                    (unsigned)k_mem_slab_num_free_get(&tx_dma), BLOCKS,
                    (unsigned)k_mem_slab_num_free_get(&rx_dma), BLOCKS);
            ret = -ETIMEDOUT;
            break;
        }
        k_msleep(1);
    }
    if (!ret) { stopping = false; stream_error = 0; }
    k_mutex_unlock(&pump_lock);
    return ret;
}
int liot_codec_port_deinit(void)
{
    if (!initialized) return 0;
    if (powered || running || stopping) return -EBUSY;
    if (configured) {
        struct i2s_config zero = {0};
        int ret = i2s_configure(audio, I2S_DIR_BOTH, &zero);
        if (ret) return ret;
    }
    configured = initialized = false;
    return 0;
}

/* Poll software queues with one deadline across every block and lock wait.
 * No driver timeout is changed by a caller; simultaneous RX/TX are independent. */
static int io(void *p, size_t size, size_t *done, int32_t ms, bool tx)
{
    if (!done) return -EINVAL;
    *done = 0;
    if (!p || !size || size % 4 || ms < -1) return -EINVAL;
    int64_t end = ms < 0 ? INT64_MAX : k_uptime_get() + ms;
    struct k_mutex *call = tx ? &tx_call : &rx_call;
    if (k_mutex_lock(call, K_NO_WAIT)) return -EBUSY;
    int ret = 0;
    while (*done < size) {
        size_t before = *done;
        if (k_mutex_lock(&pump_lock, K_NO_WAIT)) {
            if (k_uptime_get() >= end) { ret = ms == 0 ? -EAGAIN : -ETIMEDOUT; break; }
            k_msleep(1);
            continue;
        }
        if (!running || !(config.mode & (tx ? LIOT_CODEC_PLAYBACK : LIOT_CODEC_RECORD)))
            ret = -EAGAIN;
        else if (stream_error) ret = stream_error;
        else if (tx) {
            static struct pcm_block block; /* Protected by tx_call. */
            block.size = MIN(size - *done, BLOCK);
            memcpy(block.data, (uint8_t *)p + *done, block.size);
            if (!k_msgq_put(&tx_pcm, &block, K_NO_WAIT)) *done += block.size;
        } else {
            if (rx_offset == rx_pending.size && !k_msgq_get(&rx_pcm, &rx_pending, K_NO_WAIT))
                rx_offset = 0;
            if (rx_offset < rx_pending.size) {
                size_t n = MIN(size - *done, rx_pending.size - rx_offset);
                memcpy((uint8_t *)p + *done, rx_pending.data + rx_offset, n);
                rx_offset += n;
                *done += n;
            }
        }
        k_mutex_unlock(&pump_lock);
        if (ret || *done == size) break;
        if (ms == 0 && *done != before) continue;
        if (k_uptime_get() >= end) { ret = ms == 0 ? -EAGAIN : -ETIMEDOUT; break; }
        k_msleep(1);
    }
    k_mutex_unlock(call);
    return ret;
}
int liot_codec_port_audio_write(const void *p, size_t n, size_t *d, int32_t t)
{ return io((void *)p, n, d, t, true); }
int liot_codec_port_audio_read(void *p, size_t n, size_t *d, int32_t t)
{ return io(p, n, d, t, false); }

int liot_codec_port_audio_get_stats(struct liot_codec_port_audio_stats *stats)
{
    if (stats == NULL) return -EINVAL;
    k_mutex_lock(&pump_lock, K_FOREVER);
    *stats = (struct liot_codec_port_audio_stats){.tx_bytes = tx_submitted_bytes,
        .tx_blocks = tx_submitted_blocks, .rx_bytes = rx_received_bytes,
        .rx_blocks = rx_received_blocks, .stream_error = stream_error};
    k_mutex_unlock(&pump_lock);
    return 0;
}
