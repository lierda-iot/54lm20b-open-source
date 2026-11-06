/* SPDX-License-Identifier: Apache-2.0 */
#include <errno.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/crc.h>
#include <zephyr/sys/util.h>
#include "pcm_store.h"

#define SECTOR 4096U
#define HEADER_SIZE 64U
#define PCM_MAGIC 0x314d4350U /* PCM1 */
#define AUDIO_MAGIC 0x32445541U /* AUD2 */
#define COMMITTED 0x444f4f47U /* GOOD */
static const struct flash_area *meta, *audio;
static struct pcm_info incoming;
static uint32_t cursor, running_crc;
static bool active;
static uint8_t scratch[1024] __aligned(4);

int pcm_store_init(void)
{
    if (meta && audio) return 0;
    int ret = flash_area_open(PARTITION_ID(pcm_metadata), &meta);
    if (ret) return ret;
    ret = flash_area_open(PARTITION_ID(pcm_data), &audio);
    if (ret) goto fail;
    const struct device *dev = flash_area_get_device(audio);
    if (!device_is_ready(dev)) { ret = -ENODEV; goto fail; }
    struct flash_pages_info page;
    ret = flash_get_page_info_by_offs(dev, audio->fa_off, &page);
    if (ret) goto fail;
    if (meta->fa_size != SECTOR || audio->fa_size % SECTOR ||
        audio->fa_off % SECTOR || page.size != SECTOR ||
        flash_get_write_block_size(dev) != 1) {
        ret = -EINVAL;
        goto fail;
    }
    return 0;
fail:
    if (audio) flash_area_close(audio);
    flash_area_close(meta);
    meta = audio = NULL;
    return ret;
}

uint32_t pcm_store_capacity(void) { return audio ? audio->fa_size : 0; }
uint32_t pcm_store_offset(void) { return cursor; }
void pcm_store_abort(void) { active = false; }

int pcm_store_info(struct pcm_info *info)
{
    uint8_t h[HEADER_SIZE];
    if (!meta || !info) return -EINVAL;
    int ret = flash_area_read(meta, 0, h, sizeof(h));
    if (ret) return ret;
    if (sys_get_le32(h) == PCM_MAGIC) {
        if (sys_get_le32(h + 4) != 1 ||
            sys_get_le32(h + 8) != 16000 || sys_get_le32(h + 12) != 0x00010010 ||
            sys_get_le32(h + 24) != crc32_ieee(h, 24) ||
            sys_get_le32(h + 28) != COMMITTED) return -ENOENT;
        info->length = sys_get_le32(h + 16);
        info->crc32 = sys_get_le32(h + 20);
        info->format = AUDIO_PCM;
    } else if (sys_get_le32(h) == AUDIO_MAGIC) {
        if (sys_get_le32(h + 4) != 2 || sys_get_le32(h + 8) != HEADER_SIZE ||
            sys_get_le32(h + 12) > AUDIO_MP3 || sys_get_le32(h + 16) != 16000 ||
            sys_get_le32(h + 20) != 1 || sys_get_le32(h + 24) != 16 ||
            sys_get_le32(h + 56) != crc32_ieee(h, 56) ||
            sys_get_le32(h + 60) != COMMITTED) return -ENOENT;
        for (size_t i = 36; i < 56; i += 4)
            if (sys_get_le32(h + i)) return -ENOENT;
        info->format = sys_get_le32(h + 12);
        info->length = sys_get_le32(h + 28);
        info->crc32 = sys_get_le32(h + 32);
    } else return -ENOENT;
    if (!info->length || (info->format == AUDIO_PCM && info->length % 2) ||
        info->length > audio->fa_size) return -ENOENT;
    return 0;
}

int pcm_store_begin(const struct pcm_info *info)
{
    if (!audio || !info || !info->length || info->format > AUDIO_MP3 ||
        (info->format == AUDIO_PCM && info->length % 2) ||
        info->length > audio->fa_size) return -EINVAL;
    active = false;
    int ret = flash_area_erase(meta, 0, meta->fa_size);
    if (ret) return ret;
    incoming = *info;
    cursor = running_crc = 0;
    active = true;
    return 0;
}

int pcm_store_read(uint32_t offset, void *data, size_t length)
{
    if (active) return -EBUSY;
    if (!audio || !data || !length ||
        offset > audio->fa_size || length > audio->fa_size - offset) return -EINVAL;
    return flash_area_read(audio, offset, data, length);
}

int pcm_store_verify(const struct pcm_info *info)
{
    if (!audio || !info || !info->length || info->format > AUDIO_MP3 ||
        (info->format == AUDIO_PCM && info->length % 2) ||
        info->length > audio->fa_size) return -EINVAL;
    if (active) return -EBUSY;
    uint32_t crc = 0;
    for (uint32_t offset = 0; offset < info->length;) {
        size_t n = MIN(sizeof(scratch), info->length - offset);
        int ret = pcm_store_read(offset, scratch, n);
        if (ret) return ret;
        crc = crc32_ieee_update(crc, scratch, n);
        offset += n;
    }
    return crc == info->crc32 ? 0 : -EBADMSG;
}

int pcm_store_append(uint32_t offset, const uint8_t *data, size_t length)
{
    if (!active) return -EPIPE;
    if (!data || !length || (incoming.format == AUDIO_PCM && length % 2) || offset != cursor ||
        length > incoming.length - cursor) return -EINVAL;
    while (length) {
        int ret;
        if (cursor % SECTOR == 0) {
            ret = flash_area_erase(audio, cursor, SECTOR);
            if (ret) { active = false; return ret; }
        }
        size_t n = MIN(length, SECTOR - cursor % SECTOR);
        n = MIN(n, sizeof(scratch));
        ret = flash_area_write(audio, cursor, data, n);
        if (!ret) ret = flash_area_read(audio, cursor, scratch, n);
        if (!ret && memcmp(data, scratch, n)) ret = -EIO;
        if (ret) { active = false; return ret; }
        running_crc = crc32_ieee_update(running_crc, data, n);
        cursor += n;
        data += n;
        length -= n;
    }
    return 0;
}

int pcm_store_finish(void)
{
    if (!active || cursor != incoming.length) return -EPIPE;
    active = false;
    if (running_crc != incoming.crc32) return -EBADMSG;
    uint32_t crc = 0;
    for (uint32_t off = 0; off < cursor;) {
        size_t n = MIN(sizeof(scratch), cursor - off);
        int ret = flash_area_read(audio, off, scratch, n);
        if (ret) return ret;
        crc = crc32_ieee_update(crc, scratch, n);
        off += n;
    }
    if (crc != incoming.crc32) return -EBADMSG;
    uint8_t h[HEADER_SIZE] = { 0 };
    size_t header_size;
    if (incoming.format == AUDIO_MP3) {
        sys_put_le32(AUDIO_MAGIC, h);
        sys_put_le32(2, h + 4);
        sys_put_le32(HEADER_SIZE, h + 8);
        sys_put_le32(AUDIO_MP3, h + 12);
        sys_put_le32(16000, h + 16);
        sys_put_le32(1, h + 20);
        sys_put_le32(16, h + 24);
        sys_put_le32(cursor, h + 28);
        sys_put_le32(crc, h + 32);
        sys_put_le32(crc32_ieee(h, 56), h + 56);
        sys_put_le32(COMMITTED, h + 60);
        header_size = HEADER_SIZE;
    } else {
        sys_put_le32(PCM_MAGIC, h);
        sys_put_le32(1, h + 4);
        sys_put_le32(16000, h + 8);
        sys_put_le32(0x00010010, h + 12); /* channels=1, bits=16 */
        sys_put_le32(cursor, h + 16);
        sys_put_le32(crc, h + 20);
        sys_put_le32(crc32_ieee(h, 24), h + 24);
        sys_put_le32(COMMITTED, h + 28);
        header_size = 32;
    }
    int ret = flash_area_write(meta, 0, h, header_size - 4);
    if (!ret) ret = flash_area_write(meta, header_size - 4, h + header_size - 4, 4);
    uint8_t check[HEADER_SIZE];
    if (!ret) ret = flash_area_read(meta, 0, check, header_size);
    if (!ret && memcmp(h, check, header_size)) ret = -EIO;
    return ret;
}
