#ifndef E_BADGE_ALBUM_STORE_H
#define E_BADGE_ALBUM_STORE_H
#include "e_badge_album_codec.h"
#define EB_ALBUM_BYTES 0x200000U
#define EB_ALBUM_DATA 4096U
#define EB_ALBUM_MAX_FILES 16U
#define EB_ALBUM_COMMIT 0x51a7c0deU
struct eb_album_store_io
{
    void *context;
    int (*read)(void *, uint32_t, void *, size_t);
    int (*write)(void *, uint32_t, const void *, size_t);
    int (*erase)(void *, uint32_t, size_t);
    void (*yield)(void *);
};
struct eb_album_entry
{
    uint32_t offset, size, crc;
    uint16_t format;
    char name[48];
};
struct eb_album_store
{
    struct eb_album_store_io io;
    struct eb_album_entry entries[EB_ALBUM_MAX_FILES];
    uint32_t length, expected_crc, cursor, crc, count;
    bool owned, committed, active;
};
int eb_album_store_init(struct eb_album_store *, const struct eb_album_store_io *);
int eb_album_store_begin(struct eb_album_store *, uint32_t size, uint32_t crc, bool consent);
int eb_album_store_append(struct eb_album_store *, uint32_t offset, const void *, size_t);
int eb_album_store_finish(struct eb_album_store *);
void eb_album_store_abort(struct eb_album_store *);
int eb_album_store_read(struct eb_album_store *, unsigned index, uint32_t offset, void *, size_t);
/* Caller supplies the I/O callbacks and context. Sets size and CRC policy. */
int eb_album_store_prepare(struct eb_album_store *, unsigned index, struct eb_album_io *);
#endif
