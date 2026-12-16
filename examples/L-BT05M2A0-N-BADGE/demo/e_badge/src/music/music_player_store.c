#include "music_player_store.h"
#include <errno.h>
#include <string.h>

#define MUSIC_PLAYER_MAGIC 0x3153554dU /* MUS1 */
#define MUSIC_PLAYER_COMMIT 0x444f4f47U
static uint32_t music_player_get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void music_player_put32(uint8_t *p, uint32_t n)
{
    for (unsigned int i = 0; i < 4; ++i)
    {
        p[i] = (uint8_t)(n >> (i * 8));
    }
}
uint32_t music_player_crc32(uint32_t previous, const void *data, size_t size)
{
    const uint8_t *p = data;
    uint32_t crc = ~previous;
    for (size_t i = 0; i < size; ++i)
    {
        crc ^= p[i];
        for (unsigned int bit = 0; bit < 8; ++bit)
        {
            crc = (crc >> 1) ^ (0xedb88320U & (0U - (crc & 1U)));
        }
    }
    return ~crc;
}
static bool music_player_song_valid(const struct music_player_song *song)
{
    return song->length > 0 && song->length <= MUSIC_PLAYER_FLASH_BYTES - MUSIC_PLAYER_SECTOR &&
           song->samples > 0 && song->samples <= MUSIC_PLAYER_RATE * 3600U;
}
static void music_player_header(uint8_t h[64], const struct music_player_song *song)
{
    memset(h, 0, 64);
    music_player_put32(h, MUSIC_PLAYER_MAGIC);
    music_player_put32(h + 4, 1);
    music_player_put32(h + 8, 64);
    music_player_put32(h + 12, MUSIC_PLAYER_RATE);
    music_player_put32(h + 16, 1);
    music_player_put32(h + 20, 16);
    music_player_put32(h + 24, song->length);
    music_player_put32(h + 28, song->crc);
    music_player_put32(h + 32, song->samples);
    music_player_put32(h + 56, music_player_crc32(0, h, 56));
    memset(h + 60, 0xff, 4);
}
int music_player_store_init(struct music_player_store *store, const struct music_player_store_io *io)
{
    if (!store || !io || !io->read || !io->write || !io->erase)
    {
        return -EINVAL;
    }
    memset(store, 0, sizeof(*store));
    store->io = *io;
    uint8_t h[64], expected[64];
    int ret = io->read(io->context, 0, h, sizeof(h));
    if (ret != 0)
    {
        return ret;
    }
    struct music_player_song song = {music_player_get32(h + 24), music_player_get32(h + 28),
                                    music_player_get32(h + 32)};
    music_player_header(expected, &song);
    store->owned = music_player_song_valid(&song) && memcmp(h, expected, 60) == 0;
    store->committed = store->owned && music_player_get32(h + 60) == MUSIC_PLAYER_COMMIT;
    if (store->owned)
    {
        store->song = song;
    }
    return 0;
}
int music_player_store_begin(struct music_player_store *store, const struct music_player_song *song,
                             bool erase_existing)
{
    if (!store || !song || !music_player_song_valid(song))
    {
        return -EINVAL;
    }
    if (store->active)
    {
        return -EBUSY;
    }
    if (!store->owned && !erase_existing)
    {
        return -EACCES;
    }
    store->committed = false;
    store->owned = false;
    uint32_t bytes = erase_existing ? MUSIC_PLAYER_FLASH_BYTES : MUSIC_PLAYER_SECTOR;
    for (uint32_t offset = 0; offset < bytes;)
    {
        uint32_t n = bytes - offset;
        if (n > 65536U)
        {
            n = 65536U;
        }
        int ret = store->io.erase(store->io.context, offset, n);
        if (ret != 0)
        {
            return ret;
        }
        offset += n;
        if (store->io.progress)
        {
            store->io.progress(store->io.context, offset, bytes);
        }
    }
    uint8_t h[64], check[64];
    music_player_header(h, song);
    int ret = store->io.write(store->io.context, 0, h, 60);
    if (ret == 0)
    {
        ret = store->io.read(store->io.context, 0, check, sizeof(check));
    }
    if (ret == 0 && memcmp(h, check, sizeof(h)) != 0)
    {
        ret = -EBADMSG;
    }
    if (ret != 0)
    {
        return ret;
    }
    store->song = *song;
    store->cursor = 0;
    store->blank = erase_existing;
    store->owned = store->active = true;
    return 0;
}
int music_player_store_append(struct music_player_store *store, uint32_t offset, const void *data, size_t size)
{
    if (!store || !store->active)
    {
        return -EPIPE;
    }
    if (!data || !size || offset != store->cursor || size > store->song.length - store->cursor)
    {
        return -EINVAL;
    }
    const uint8_t *p = data;
    uint8_t check[512];
    while (size)
    {
        uint32_t pos = MUSIC_PLAYER_SECTOR + store->cursor;
        int ret = 0;
        if (!store->blank && store->cursor % MUSIC_PLAYER_SECTOR == 0)
        {
            ret = store->io.erase(store->io.context, pos, MUSIC_PLAYER_SECTOR);
        }
        size_t n = MUSIC_PLAYER_SECTOR - store->cursor % MUSIC_PLAYER_SECTOR;
        if (n > size)
        {
            n = size;
        }
        if (n > sizeof(check))
        {
            n = sizeof(check);
        }
        if (ret == 0)
        {
            ret = store->io.write(store->io.context, pos, p, n);
        }
        if (ret == 0)
        {
            ret = store->io.read(store->io.context, pos, check, n);
        }
        if (ret == 0 && memcmp(p, check, n) != 0)
        {
            ret = -EBADMSG;
        }
        if (ret != 0)
        {
            store->active = false;
            return ret;
        }
        store->cursor += (uint32_t)n;
        p += n;
        size -= n;
    }
    return 0;
}
int music_player_store_read(void *context, uint32_t offset, void *data, size_t size)
{
    struct music_player_store *store = context;
    if (!store || !data || !size || (!store->committed && !(store->active && store->cursor == store->song.length)) ||
        offset > store->song.length || size > store->song.length - offset)
    {
        return -EINVAL;
    }
    return store->io.read(store->io.context, MUSIC_PLAYER_SECTOR + offset, data, size);
}
int music_player_store_verify(struct music_player_store *store)
{
    if (!store || !store->song.length) return -EINVAL;
    uint8_t data[1024];
    uint32_t crc = 0;
    for (uint32_t offset = 0; offset < store->song.length;)
    {
        size_t n = store->song.length - offset;
        if (n > sizeof(data))
        {
            n = sizeof(data);
        }
        int ret = music_player_store_read(store, offset, data, n);
        if (ret != 0)
        {
            return ret;
        }
        crc = music_player_crc32(crc, data, n);
        offset += (uint32_t)n;
    }
    return crc == store->song.crc ? 0 : -EBADMSG;
}
int music_player_store_finish(struct music_player_store *store)
{
    if (!store || !store->active || store->cursor != store->song.length)
    {
        return -EPIPE;
    }
    int ret = music_player_store_verify(store);
    if (ret != 0)
    {
        store->active = false;
        return ret;
    }
    uint8_t commit[4], check[4];
    music_player_put32(commit, MUSIC_PLAYER_COMMIT);
    ret = store->io.write(store->io.context, 60, commit, sizeof(commit));
    if (ret == 0)
    {
        ret = store->io.read(store->io.context, 60, check, sizeof(check));
    }
    if (ret == 0 && memcmp(commit, check, sizeof(commit)) != 0)
    {
        ret = -EBADMSG;
    }
    store->committed = ret == 0;
    store->active = false;
    return ret;
}
void music_player_store_abort(struct music_player_store *store)
{
    if (store)
    {
        store->active = false;
    }
}
