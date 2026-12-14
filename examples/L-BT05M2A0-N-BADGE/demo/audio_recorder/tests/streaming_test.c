/* Exercise the actual store/session against NOR bit rules and injected faults. */
#include "audio_recorder_store.h"
#include "audio_recorder_session.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

static uint8_t flash[AUDIO_RECORDER_STORE_BYTES];
static uint8_t pcm[AUDIO_RECORDER_RAM_BYTES], loaded[AUDIO_RECORDER_RAM_BYTES];
static struct audio_recorder_store store;
static unsigned int payload_writes, erases, last_erased, reads;
static size_t read_bytes;
static int fail_offset, corrupt_read_offset, fail_read_offset;
static size_t fail_prefix;
static bool fail_after_write;

static int test_read(void *context, uint32_t offset, void *data, size_t size)
{
    (void)context;
    assert(offset + size <= sizeof(flash));
    ++reads;
    read_bytes += size;
    if ((int)offset == fail_read_offset)
    {
        fail_read_offset = -1;
        return -EIO;
    }
    memcpy(data, flash + offset, size);
    if ((int)offset == corrupt_read_offset)
    {
        ((uint8_t *)data)[0] ^= 1U;
        corrupt_read_offset = -1;
    }
    return 0;
}

static int test_write(void *context, uint32_t offset, const void *data, size_t size)
{
    (void)context;
    const uint8_t *p = data;
    bool fail = (int)offset == fail_offset;
    size_t count = fail && !fail_after_write ? fail_prefix : size;

    assert(offset + size <= sizeof(flash));
    if (offset % AUDIO_RECORDER_SLOT_BYTES >= AUDIO_RECORDER_DATA_OFFSET)
    {
        ++payload_writes;
    }
    for (size_t i = 0; i < count; ++i)
    {
        assert((flash[offset + i] & p[i]) == p[i]); /* NOR never sets a bit. */
        flash[offset + i] &= p[i];
    }
    if (fail)
    {
        fail_offset = -1;
        return -EIO;
    }
    return 0;
}

static int test_erase(void *context, uint32_t offset, size_t size)
{
    (void)context;
    assert(offset % 4096U == 0 && size == 4096U && offset + size <= sizeof(flash));
    last_erased = offset;
    ++erases;
    memset(flash + offset, 0xff, size);
    return 0;
}

static const struct audio_recorder_store_io io = {
    .read = test_read, .write = test_write, .erase = test_erase,
};

static uint32_t test_get32(uint32_t offset)
{
    return (uint32_t)flash[offset] | ((uint32_t)flash[offset + 1] << 8) |
           ((uint32_t)flash[offset + 2] << 16) | ((uint32_t)flash[offset + 3] << 24);
}

static void test_reset(void)
{
    memset(flash, 0xff, sizeof(flash));
    for (size_t i = 0; i < sizeof(pcm); ++i)
    {
        pcm[i] = (uint8_t)(i * 17U + (i >> 8));
    }
    payload_writes = erases = last_erased = reads = 0;
    read_bytes = 0;
    fail_offset = corrupt_read_offset = fail_read_offset = -1;
    fail_prefix = 0;
    fail_after_write = false;
    assert(audio_recorder_store_init(&store, &io) == 0);
}

static void test_save_and_legacy(void)
{
    test_reset();
    assert(audio_recorder_store_begin(&store) == 0);
    assert(audio_recorder_store_begin(&store) == -EBUSY);
    assert(audio_recorder_store_append(&store, pcm, 4096) == 0);
    assert(payload_writes == 8 && store.count == 0 && test_get32(0) == UINT32_MAX);
    unsigned int writes = payload_writes, erased = erases;
    uint32_t id;
    assert(audio_recorder_store_finish(&store, &id) == 0 && id == 1);
    assert(payload_writes == writes && erases == erased); /* No PCM/erase at Stop. */
    assert(test_get32(28) == 0x51a7c0deU);
    assert(test_get32(16) == 4096 && test_get32(20) == audio_recorder_crc32(0, pcm, 4096));
    /* Legacy ACR1 recordings have the same primary header/PCM and no reservation. */
    memset(flash + 32, 0xff, 32);
    assert(audio_recorder_store_init(&store, &io) == 0 && store.count == 1);
    size_t size;
    assert(audio_recorder_store_load(&store, id, loaded, sizeof(loaded), &size) == 0);
    assert(size == 4096 && memcmp(pcm, loaded, size) == 0);
    assert(audio_recorder_store_delete(&store, id) == 0 && erases == erased);
    assert(test_get32(28) == 0 && audio_recorder_store_free(&store) == 16);
    assert(audio_recorder_store_init(&store, &io) == 0 && store.count == 0);
    /* Unused Flash is preferred over erasing a deleted slot on demand. */
    assert(audio_recorder_store_begin(&store) == 0 && store.stream_slot == 1 && erases == erased);
    assert(audio_recorder_store_append(&store, pcm, 514) == 0);
    assert(audio_recorder_store_finish(&store, &id) == 0 && id == 2);
    flash[AUDIO_RECORDER_SLOT_BYTES + 4096] ^= 1;
    assert(audio_recorder_store_load(&store, id, loaded, sizeof(loaded), &size) == -EBADMSG);
}

static void test_reset_and_unknown(void)
{
    test_reset();
    /* Force reuse so interrupted erase/header recovery is exercised even though
     * the allocator normally prefers an untouched slot. */
    for (unsigned int slot = 1; slot < AUDIO_RECORDER_MAX_CLIPS; ++slot)
    {
        flash[slot * AUDIO_RECORDER_SLOT_BYTES] = 0;
    }
    assert(audio_recorder_store_init(&store, &io) == 0);
    assert(audio_recorder_store_begin(&store) == 0);
    assert(audio_recorder_store_append(&store, pcm, 1024) == 0);
    /* Reset during capture: no clip exposed, reservation survives and is reclaimable. */
    assert(audio_recorder_store_init(&store, &io) == 0 && store.count == 0);
    assert(audio_recorder_store_free(&store) == 1);
    assert(audio_recorder_store_begin(&store) == 0 && erases == 64 && last_erased == 0);
    assert(audio_recorder_store_append(&store, pcm, 1024) == 0);
    fail_offset = 0;
    fail_prefix = 9; /* Reset/torn write of the final primary header. */
    uint32_t id;
    assert(audio_recorder_store_finish(&store, &id) == -EIO);
    audio_recorder_store_abort(&store);
    assert(audio_recorder_store_init(&store, &io) == 0 && store.count == 0);
    assert(audio_recorder_store_save(&store, pcm, 1024, &id) == 0 && id == 1);
    assert(erases == 128 && last_erased == 0);
    test_reset();
    flash[8192] = 0; /* Erased header does not make unknown payload safe to erase. */
    assert(audio_recorder_store_begin(&store) == 0 && store.stream_slot == 1);
    assert(flash[8192] == 0 && erases == 0);
    assert(audio_recorder_store_append(&store, pcm, 512) == 0);
    assert(audio_recorder_store_finish(&store, &id) == 0);
    assert(audio_recorder_store_free(&store) == 14);
}

static void test_errors_and_retry(void)
{
    test_reset();
    assert(audio_recorder_store_begin(&store) == 0);
    fail_offset = 4096;
    fail_prefix = 16;
    assert(audio_recorder_store_append(&store, pcm, 512) == -EIO);
    uint32_t id;
    assert(audio_recorder_store_finish(&store, &id) != 0 && store.count == 0);
    audio_recorder_store_abort(&store);
    assert(audio_recorder_store_save(&store, pcm, 512, &id) == 0 && store.count == 1);
    test_reset();
    assert(audio_recorder_store_begin(&store) == 0);
    corrupt_read_offset = 4096;
    assert(audio_recorder_store_append(&store, pcm, 512) == -EBADMSG);
    audio_recorder_store_abort(&store);
    assert(audio_recorder_store_save(&store, pcm, 512, &id) == 0);
    test_reset();
    fail_offset = 28;
    fail_after_write = true; /* Commit physically succeeds but transport reports failure. */
    assert(audio_recorder_store_save(&store, pcm, 512, &id) == -EIO);
    unsigned int writes = payload_writes;
    assert(audio_recorder_store_prepare_next(&store) == -EBUSY && erases == 0);
    assert(audio_recorder_store_save(&store, pcm, 512, &id) == 0 && id == 1 && store.count == 1);
    assert(payload_writes == writes); /* Retry must not append a duplicate. */
    test_reset();
    assert(audio_recorder_store_begin(&store) == 0);
    assert(audio_recorder_store_append(&store, pcm, 512) == 0);
    fail_read_offset = AUDIO_RECORDER_SLOT_BYTES; /* Scan fails after commit. */
    assert(audio_recorder_store_finish(&store, &id) == -EIO);
    audio_recorder_store_abort(&store);
    /* A new transaction rechecks Flash and must preserve that committed clip. */
    assert(audio_recorder_store_begin(&store) == 0 && store.stream_slot == 1 && store.count == 1);
    assert(audio_recorder_store_append(&store, pcm, 512) == 0);
    assert(audio_recorder_store_finish(&store, &id) == 0 && id == 2);
}

static void test_full(void)
{
    test_reset();
    uint32_t id;
    for (unsigned int i = 0; i < 16; ++i)
    {
        assert(audio_recorder_store_save(&store, pcm, 512, &id) == 0 && id == i + 1);
    }
    assert(audio_recorder_store_begin(&store) == -ENOSPC && erases == 0);
    assert(audio_recorder_store_delete(&store, 7) == 0);
    assert(audio_recorder_store_save(&store, pcm, 512, &id) == 0 && id == 17 && store.count == 16);
    assert(erases == 64 && last_erased == 6 * AUDIO_RECORDER_SLOT_BYTES);
}

static void test_idle_preparation(void)
{
    test_reset();
    int ret;
    unsigned int steps = 0;
    do
    {
        unsigned int old_reads = reads, old_erases = erases;
        ret = audio_recorder_store_prepare_next(&store);
        assert(reads == old_reads + 1 && erases == old_erases);
        assert(ret == 0 || ret == -EAGAIN);
        ++steps;
    } while (ret == -EAGAIN);
    assert(steps == AUDIO_RECORDER_SLOT_BYTES / 512U && store.prepared_slot == 0);
    assert(audio_recorder_store_init(&store, &io) == 0 && store.prepared_slot == -1);
    assert(audio_recorder_store_prepare_next(&store) == -EAGAIN && store.prepare_offset == 512);
    while (audio_recorder_store_prepare_next(&store) == -EAGAIN)
    {
    }
    size_t before = read_bytes;
    assert(audio_recorder_store_begin(&store) == 0 && store.stream_slot == 0);
    assert(read_bytes - before < 4096U && erases == 0); /* No whole-slot work on warm Start. */
    uint32_t id;
    assert(audio_recorder_store_append(&store, pcm, 512) == 0);
    assert(audio_recorder_store_finish(&store, &id) == 0);
    assert(audio_recorder_store_prepare_next(&store) == -EAGAIN && store.prepare_offset == 512);
    size_t size;
    assert(audio_recorder_store_load(&store, id, loaded, sizeof(loaded), &size) == 0);
    assert(size == 512 && memcmp(pcm, loaded, size) == 0); /* History stays usable between steps. */
    audio_recorder_store_abort(&store);
    assert(audio_recorder_store_init(&store, &io) == 0 && store.prepared_slot == -1);

    /* Idle reclamation is bounded and retains the live ID watermark. */
    for (unsigned int slot = 1; slot < AUDIO_RECORDER_MAX_CLIPS; ++slot)
    {
        flash[slot * AUDIO_RECORDER_SLOT_BYTES] = 0;
    }
    assert(audio_recorder_store_init(&store, &io) == 0);
    assert(audio_recorder_store_delete(&store, 1) == 0);
    steps = 0;
    do
    {
        unsigned int old_erases = erases;
        ret = audio_recorder_store_prepare_next(&store);
        assert(erases == old_erases + 1);
        ++steps;
    } while (ret == -EAGAIN);
    assert(ret == 0 && steps == 64 && last_erased == 0);
    before = read_bytes;
    assert(audio_recorder_store_begin(&store) == 0 && erases == 64);
    assert(read_bytes - before < 4096U);
    assert(audio_recorder_store_append(&store, pcm, 512) == 0);
    assert(audio_recorder_store_finish(&store, &id) == 0 && id == 2);

    /* A failed idle read does not advance the verified prefix. */
    test_reset();
    assert(audio_recorder_store_prepare_next(&store) == -EAGAIN);
    fail_read_offset = 512;
    assert(audio_recorder_store_prepare_next(&store) == -EIO && store.prepare_offset == 512);
    assert(audio_recorder_store_prepare_next(&store) == -EAGAIN && store.prepare_offset == 1024);
    assert(audio_recorder_store_begin(&store) == 0); /* Foreground resumes that preparation. */
    audio_recorder_store_abort(&store);

    /* Reboot invalidates volatile shortcuts; a changed header also invalidates a cache. */
    test_reset();
    while (audio_recorder_store_prepare_next(&store) == -EAGAIN)
    {
    }
    flash[0] = 0;
    assert(audio_recorder_store_begin(&store) == 0 && store.stream_slot == 1);
    assert(flash[0] == 0 && erases == 0);
}

struct test_capture
{
    unsigned int reads, chunks, closes, slot, stop_after;
    int read_error, chunk_error;
    bool opened;
};

static int test_open(void *context, bool record)
{
    struct test_capture *c = context;
    assert(record && !c->opened);
    c->opened = true;
    return 0;
}

static int test_close(void *context)
{
    struct test_capture *c = context;
    assert(c->opened);
    c->opened = false;
    ++c->closes;
    /* A real capture has already reached Flash before Codec is stopped. */
    assert(c->chunks == 0 || payload_writes > 0);
    return 0;
}

static int test_audio_read(void *context, void *data, size_t size, size_t *done)
{
    struct test_capture *c = context;
    uint8_t *p = data;
    assert(c->opened && size % 4 == 0);
    ++c->reads;
    if (c->read_error && c->reads == 7)
    {
        *done = 0;
        return c->read_error;
    }
    for (size_t i = 0; i < size; i += 4)
    {
        int16_t value = (int16_t)(1000 + c->reads * 3 + i / 4);
        if ((i / 4) % 2)
        {
            value = -value;
        }
        p[i] = 7;
        p[i + 1] = 0;
        p[i + 2] = (uint8_t)value;
        p[i + 3] = (uint16_t)value >> 8;
    }
    *done = size;
    return 0;
}

static int test_audio_write(void *context, const void *data, size_t size, size_t *done)
{
    (void)context; (void)data; (void)size; (void)done;
    assert(false);
    return -ENOTSUP;
}

static bool test_cancelled(void *context)
{
    struct test_capture *c = context;
    return c->chunks >= c->stop_after;
}

static void test_sleep(void *context, uint32_t ms)
{
    (void)context; (void)ms;
}

static void test_progress(void *context, bool record, uint32_t bytes)
{
    (void)context;
    assert(record && store.stream_length == bytes && store.count == 0);
}

static void test_slot(void *context, unsigned int slot)
{
    ((struct test_capture *)context)->slot = slot;
}

static int test_chunk(void *context, const uint8_t *data, size_t size)
{
    struct test_capture *c = context;
    assert(c->opened && data == pcm + store.stream_length && test_get32(0) == UINT32_MAX);
    ++c->chunks;
    int ret = audio_recorder_store_append(&store, data, size);
    return ret != 0 ? ret : c->chunk_error;
}

static void test_capture_stream(void)
{
    for (unsigned int mode = 0; mode < 5; ++mode)
    {
        test_reset();
        struct test_capture c = {.stop_after = mode == 0 ? 8 : mode == 2 ? 0 : UINT32_MAX,
                                  .slot = UINT32_MAX};
        c.read_error = mode == 3 ? -EIO : 0;
        c.chunk_error = mode == 4 ? -ENOSPC : 0;
        struct audio_recorder_session_io audio = {
            .context = &c, .open = test_open, .close = test_close, .read = test_audio_read,
            .write = test_audio_write, .cancelled = test_cancelled, .sleep_ms = test_sleep,
            .progress = test_progress, .capture_slot = test_slot, .capture_chunk = test_chunk,
        };
        assert(audio_recorder_store_begin(&store) == 0);
        size_t size;
        int ret = audio_recorder_capture(&audio, pcm, sizeof(pcm), -1, &size);
        assert(!c.opened);
        if (mode == 2)
        {
            assert(ret == 0 && size == 0 && c.closes == 0 && c.reads == 0);
        }
        else
        {
            assert(c.closes == 1 && c.slot == 1); /* Drop warmup and choose AC slot. */
        }
        if (mode == 0 || mode == 1)
        {
            assert(ret == 0 && size == (mode == 0 ? 4096U : AUDIO_RECORDER_RAM_BYTES));
            unsigned int writes = payload_writes;
            uint32_t id;
            assert(audio_recorder_store_finish(&store, &id) == 0 && payload_writes == writes);
            size_t length;
            assert(audio_recorder_store_load(&store, id, loaded, sizeof(loaded), &length) == 0);
            assert(length == size && memcmp(pcm, loaded, size) == 0);
        }
        else
        {
            assert(mode == 2 || ret == (mode == 3 ? -EIO : -ENOSPC));
            if (mode == 4)
            {
                assert(size == 512); /* Callback error must retain this RAM block for retry. */
            }
            audio_recorder_store_abort(&store);
            assert(audio_recorder_store_init(&store, &io) == 0 && store.count == 0);
        }
    }
}

int main(void)
{
    test_save_and_legacy();
    test_reset_and_unknown();
    test_errors_and_retry();
    test_full();
    test_idle_preparation();
    test_capture_stream();
    puts("PASS: bounded idle preparation, warm Start without whole-slot I/O, history between steps,");
    puts("      streaming before Stop, metadata-only finish, full/early/empty capture, legacy clips,");
    puts("      reboot/torn header recovery, NOR reclaim, CRC failures, retries, deletion and full storage");
    return 0;
}
