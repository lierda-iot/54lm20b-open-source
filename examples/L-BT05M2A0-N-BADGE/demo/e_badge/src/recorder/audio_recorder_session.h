#ifndef AUDIO_RECORDER_SESSION_H
#define AUDIO_RECORDER_SESSION_H

#include "audio_recorder_state.h"

/* One worker owns these synchronous callbacks. Stereo transport is always
 * LE16 I2S; retained RAM/Flash data is LE16 mono. capture_chunk() may
 * publish immutable PCM to a separate writer; it must not block on Flash.
 * open() must unwind a failed initialization.
 */
struct audio_recorder_session_io
{
    void *context;
    int (*open)(void *context, bool record);
    int (*close)(void *context);
    int (*read)(void *context, void *pcm, size_t size, size_t *done);
    int (*write)(void *context, const void *pcm, size_t size, size_t *done);
    bool (*cancelled)(void *context);
    void (*sleep_ms)(void *context, uint32_t ms);
    void (*progress)(void *context, bool record, uint32_t bytes);
    /* Optional, once after the first retained frame resolves the input slot. */
    void (*capture_slot)(void *context, unsigned int slot);
    /* Optional: called once per retained mono block, before progress(). RAM
     * stays unchanged until capture and any asynchronous consumer have ended.
     * A negative return stops capture; *size still includes this RAM block.
     */
    int (*capture_chunk)(void *context, const uint8_t *pcm, size_t size);
    /* Streaming playback source. Must return the exact requested mono block. */
    int (*playback_read)(void *context, uint32_t offset, void *pcm, size_t size);
};

/* input_slot: -1 selects the higher AC-energy slot after a 128 ms warmup;
 * 0/1 selects the corresponding slot. On failure no clip should be committed.
 * On early cancellation, *size is the captured duration; zero is valid.
 */
int audio_recorder_capture(const struct audio_recorder_session_io *io,
                           uint8_t *ram, size_t capacity, int input_slot, size_t *size);
/* Streaming capture owns only one temporary block. capture_chunk must copy it
 * before returning; it is reused on the next Codec read. */
int audio_recorder_capture_stream(const struct audio_recorder_session_io *io,
                                 int input_slot, size_t *size);
int audio_recorder_playback_stream(const struct audio_recorder_session_io *io, size_t size);
int audio_recorder_playback(const struct audio_recorder_session_io *io,
                            const uint8_t *ram, size_t size);

#endif
