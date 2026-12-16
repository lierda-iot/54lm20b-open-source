/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef MUSIC_PLAYER_MP3_H
#define MUSIC_PLAYER_MP3_H
#include <stddef.h>
#include <stdint.h>
typedef int (*mp3_read_fn)(void *, uint32_t, void *, size_t);
struct mp3_decoder;
int mp3_decoder_bind_workspace(void *, size_t);
/* Single synchronous instance. PCM is mono LE16, valid until next/close.
 * next: 1 = frame, 0 = EOF, negative = error. No whole-song allocation. */
int mp3_decoder_open(struct mp3_decoder **, mp3_read_fn, void *, uint32_t);
int mp3_decoder_next(struct mp3_decoder *, const uint8_t **, size_t *);
void mp3_decoder_close(struct mp3_decoder *);
/* Validate all frame boundaries/rate/channel format; count decoded samples.
 * Frame headers are scanned in 4 KiB blocks. Does not decode spectral data. */
int music_player_mp3_probe(mp3_read_fn, void *, uint32_t, uint32_t *samples);
#endif
