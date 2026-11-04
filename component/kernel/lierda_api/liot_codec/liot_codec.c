/* SPDX-License-Identifier: Apache-2.0 */
#include <errno.h>
#include <math.h>
#include <string.h>
#include <stdatomic.h>
#include "liot_codec.h"
#include "liot_codecDev.h"
#include "liot_codec_port.h"

struct liot_codec_context {
    liot_codec_config_t config;
    bool allocated, ready, running, fault;
    atomic_bool tx_busy, rx_busy;
    uint8_t volume;
    bool mute;
    float gain;
};
static struct liot_codec_context codec;

static bool valid(liot_codec_handle_t h)
{
    return h == &codec && codec.allocated;
}
static int lock(void)
{
    return liot_codec_port_lock(LIOT_CODEC_WAIT_FOREVER);
}
static int check(liot_codec_handle_t h)
{
    return valid(h) && codec.ready ? 0 : -EINVAL;
}
static int validate(const liot_codec_config_t *c)
{
    if (!c || !c->codecDev || !c->sample_rate_hz ||
        (c->mode != LIOT_CODEC_RECORD && c->mode != LIOT_CODEC_PLAYBACK &&
         c->mode != LIOT_CODEC_DUPLEX)) return -EINVAL;
    const liot_codec_Device_func_t *f = &c->codecDev->func;
    if (!f->init || !f->deinit || !f->start || !f->stop ||
        ((c->mode & LIOT_CODEC_PLAYBACK) && (!f->set_mute || !f->set_volume)))
        return -EINVAL;
    if ((c->codecDev->info.mode_mask & c->mode) != (uint32_t)c->mode ||
        c->sample_bits != 16 || c->slot_bits != 16 || c->channels != 2)
        return -ENOTSUP;
    return 0;
}

int liot_hal_codec_get_config(liot_hal_codec_handle_t h,
                              liot_codec_config_t *c, uint32_t *mclk)
{
    if (!valid(h) || !c || !mclk) return -EINVAL;
    *c = codec.config;
    *mclk = LIOT_CODEC_PORT_MCLK_HZ;
    return 0;
}
int liot_hal_codec_write_reg(liot_hal_codec_handle_t h, uint8_t r, uint8_t v)
{
    return valid(h) ? liot_codec_port_write_reg(r, v) : -EINVAL;
}
int liot_hal_codec_read_reg(liot_hal_codec_handle_t h, uint8_t r, uint8_t *v)
{
    return valid(h) && v ? liot_codec_port_read_reg(r, v) : -EINVAL;
}
void liot_hal_codec_delay_ms(uint32_t ms) { liot_codec_port_delay_ms(ms); }

int liot_codec_init(const liot_codec_config_t *c, liot_codec_handle_t *h)
{
    if (!h) return -EINVAL;
    *h = NULL;
    int ret = validate(c);
    if (ret) return ret;
    ret = lock();
    if (ret) return ret;
    if (codec.allocated) { ret = -EBUSY; goto out; }
    ret = liot_codec_port_init();
    if (ret) goto out;
    memset(&codec, 0, sizeof(codec));
    codec.config = *c;
    atomic_init(&codec.tx_busy, false);
    atomic_init(&codec.rx_busy, false);
    codec.allocated = true;
    codec.mute = true;
    bool chip_attempted = false;
    ret = liot_codec_port_set_power(true);
    if (!ret) ret = liot_codec_port_audio_configure(c);
    /* Clocks need private zero blocks; no caller PCM is submitted. */
    if (!ret) ret = liot_codec_port_audio_start();
    if (!ret) {
        chip_attempted = true;
        ret = c->codecDev->func.init(&codec);
    }
    if (!ret) ret = liot_codec_port_audio_stop();
    if (ret) {
        if (chip_attempted) (void)c->codecDev->func.deinit(&codec);
        (void)liot_codec_port_audio_stop();
        (void)liot_codec_port_set_power(false);
        (void)liot_codec_port_deinit();
        memset(&codec, 0, sizeof(codec));
    } else {
        codec.ready = true;
        *h = &codec;
    }
out:
    liot_codec_port_unlock();
    return ret;
}

static int stop_locked(void)
{
    if (codec.tx_busy || codec.rx_busy) return -EBUSY;
    if (!codec.running && !codec.fault) return 0;
    int ret = 0;
    if (!codec.running) ret = liot_codec_port_audio_start();
    if (!ret) ret = codec.config.codecDev->func.stop(&codec);
    int audio = liot_codec_port_audio_stop();
    codec.running = false;
    codec.fault = ret != 0 || audio != 0;
    return ret ? ret : audio;
}
int liot_codec_stop(liot_codec_handle_t h)
{
    int ret = lock();
    if (ret) return ret;
    ret = check(h);
    if (!ret) ret = stop_locked();
    liot_codec_port_unlock();
    return ret;
}
int liot_codec_close(liot_codec_handle_t h)
{
    int ret = lock();
    if (ret) return ret;
    ret = check(h);
    if (ret) goto out;
    if (codec.tx_busy || codec.rx_busy) { ret = -EBUSY; goto out; }
    ret = stop_locked();
    if (ret) goto out;
    /* Even a stopped chip may need MCLK during deinitialization. */
    ret = liot_codec_port_audio_start();
    if (ret) goto out;
    ret = codec.config.codecDev->func.deinit(h);
    int stopped = liot_codec_port_audio_stop();
    if (!ret) ret = stopped;
    if (ret) { codec.fault = true; goto out; }
    ret = liot_codec_port_set_power(false);
    if (!ret) ret = liot_codec_port_deinit();
    if (!ret) memset(&codec, 0, sizeof(codec));
out:
    liot_codec_port_unlock();
    return ret;
}
int liot_codec_get_config(liot_codec_handle_t h, liot_codec_config_t *c)
{
    if (!c) return -EINVAL;
    int ret = lock();
    if (ret) return ret;
    ret = check(h);
    if (!ret) *c = codec.config;
    liot_codec_port_unlock();
    return ret;
}
int liot_codec_start(liot_codec_handle_t h)
{
    int ret = lock();
    if (ret) return ret;
    ret = check(h);
    if (ret) goto out;
    if (codec.fault) { ret = -EIO; goto out; }
    if (codec.running) goto out;
    const liot_codec_Device_func_t *f = &codec.config.codecDev->func;
    ret = liot_codec_port_audio_start();
    if (!ret) ret = f->start(h);
    if (!ret && (codec.config.mode & LIOT_CODEC_RECORD) && f->set_mic_gain)
        ret = f->set_mic_gain(h, codec.gain);
    if (!ret && (codec.config.mode & LIOT_CODEC_PLAYBACK)) {
        ret = f->set_volume(h, codec.volume);
        if (!ret) ret = f->set_mute(h, codec.mute);
    }
    if (ret) {
        int chip = f->stop(h);
        int audio = liot_codec_port_audio_stop();
        codec.fault = chip != 0 || audio != 0;
    } else codec.running = true;
out:
    liot_codec_port_unlock();
    return ret;
}

static int transfer(liot_codec_handle_t h, void *p, size_t n, size_t *done,
                    int32_t timeout, bool tx)
{
    if (!done) return -EINVAL;
    *done = 0;
    if (!p || !n || n % 4 || timeout < -1) return -EINVAL;
    bool finite = timeout > 0;
    int64_t begin = liot_codec_port_uptime_ms();
    int ret = liot_codec_port_lock(timeout);
    if (ret == -EBUSY || ret == -EAGAIN) return timeout == 0 ? -EAGAIN : -ETIMEDOUT;
    if (ret) return ret;
    ret = check(h);
    atomic_bool *busy = tx ? &codec.tx_busy : &codec.rx_busy;
    if (!ret && codec.fault) ret = -EIO;
    if (!ret && !codec.running) ret = -EAGAIN;
    if (!ret && !(codec.config.mode & (tx ? LIOT_CODEC_PLAYBACK : LIOT_CODEC_RECORD)))
        ret = -ENOTSUP;
    if (!ret && *busy) ret = -EBUSY;
    if (!ret) *busy = true;
    liot_codec_port_unlock();
    if (ret) return ret;
    if (timeout > 0) {
        int64_t left = timeout - (liot_codec_port_uptime_ms() - begin);
        timeout = left > 0 ? (int32_t)left : 0;
    }
    ret = tx ? liot_codec_port_audio_write(p, n, done, timeout) :
               liot_codec_port_audio_read(p, n, done, timeout);
    /* No second lifecycle-lock wait after the transfer's deadline. Stop and
     * close observe these atomic direction flags under the lifecycle lock. */
    atomic_store(busy, false);
    if (ret == -EAGAIN && finite && timeout == 0)
        return -ETIMEDOUT;
    return ret;
}
int liot_codec_write(liot_codec_handle_t h, const void *p, size_t n, size_t *d, int32_t t)
{ return transfer(h, (void *)p, n, d, t, true); }
int liot_codec_read(liot_codec_handle_t h, void *p, size_t n, size_t *d, int32_t t)
{ return transfer(h, p, n, d, t, false); }

static int setting(liot_codec_handle_t h, int kind, uint8_t value, float db)
{
    if ((kind == 0 && value > 100) || (kind == 2 && !isfinite(db)))
        return -EINVAL;
    int ret = lock();
    if (ret) return ret;
    ret = check(h);
    if (ret) goto out;
    if (codec.fault) { ret = -EIO; goto out; }
    const liot_codec_Device_func_t *f = &codec.config.codecDev->func;
    if (!(codec.config.mode & (kind == 2 ? LIOT_CODEC_RECORD : LIOT_CODEC_PLAYBACK))) {
        ret = -ENOTSUP; goto out;
    }
    if (kind == 2 && !f->set_mic_gain) { ret = -ENOTSUP; goto out; }
    /* Gain is also checked by the device while stopped; I2C power stays on.
     * The service saves it only if the device accepts this exact dB value. */
    if (kind == 2) ret = f->set_mic_gain(h, db);
    else if (codec.running) ret = kind == 0 ? f->set_volume(h, value) : f->set_mute(h, value);
    if (ret) {
        int rollback = kind == 2 ? f->set_mic_gain(h, codec.gain) :
                       kind == 0 ? f->set_volume(h, codec.volume) : f->set_mute(h, codec.mute);
        if (rollback) codec.fault = true;
    } else if (kind == 0) codec.volume = value;
    else if (kind == 1) codec.mute = value;
    else codec.gain = db;
out:
    liot_codec_port_unlock();
    return ret;
}
int liot_codec_set_volume(liot_codec_handle_t h, uint8_t v) { return setting(h, 0, v, 0); }
int liot_codec_set_mute(liot_codec_handle_t h, bool m) { return setting(h, 1, m, 0); }
int liot_codec_set_mic_gain(liot_codec_handle_t h, float g) { return setting(h, 2, 0, g); }
