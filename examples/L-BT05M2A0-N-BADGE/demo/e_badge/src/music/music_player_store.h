#ifndef MUSIC_PLAYER_STORE_H
#define MUSIC_PLAYER_STORE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MUSIC_IMPORT_ERASE_LEGACY_RECORDINGS 2U
#define MUSIC_PLAYER_RATE 8000U
#define MUSIC_PLAYER_SECTOR 4096U
#ifndef MUSIC_PLAYER_FLASH_BYTES
#define MUSIC_PLAYER_FLASH_BYTES 0x200000U
#endif
struct music_player_song
{
    uint32_t length, crc, samples;
};
struct music_player_store_io
{
    void *context;
    int (*read)(void *, uint32_t, void *, size_t);
    int (*write)(void *, uint32_t, const void *, size_t);
    int (*erase)(void *, uint32_t, size_t);
    void (*progress)(void *, uint32_t, uint32_t);
};
struct music_player_store
{
    struct music_player_store_io io;
    struct music_player_song song;
    uint32_t cursor;
    bool active, blank, owned, committed;
};
uint32_t music_player_crc32(uint32_t previous, const void *data, size_t size);
int music_player_store_init(struct music_player_store *, const struct music_player_store_io *);
/* erase_existing must be explicit for blank/foreign/damaged metadata. It wipes
 * the whole independent-demo area, including old recorder data. No auto-format.
 */
int music_player_store_begin(struct music_player_store *, const struct music_player_song *, bool erase_existing);
int music_player_store_append(struct music_player_store *, uint32_t offset, const void *, size_t);
int music_player_store_finish(struct music_player_store *);
void music_player_store_abort(struct music_player_store *);
/* Read compressed bytes, bounded to the committed song or fully received staging song. */
int music_player_store_read(void *, uint32_t offset, void *, size_t);
int music_player_store_verify(struct music_player_store *);
#endif
