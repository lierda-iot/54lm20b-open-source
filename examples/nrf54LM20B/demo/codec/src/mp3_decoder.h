/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef CODEC_MP3_DECODER_H
#define CODEC_MP3_DECODER_H
#include <stddef.h>
#include <stdint.h>
typedef int (*mp3_read_fn)(void *context, uint32_t offset, void *data, size_t length);
struct mp3_decoder;
/* One synchronous instance. read must return 0 or a negative errno.
 * next returns one mono LE16 frame (1), EOF (0), or negative errno.
 * The returned samples remain valid until next/close. No Flash/I2S dependency.
 */
int mp3_decoder_open(struct mp3_decoder **out, mp3_read_fn read, void *context, uint32_t bytes);
int mp3_decoder_next(struct mp3_decoder *decoder, const uint8_t **pcm, size_t *samples);
void mp3_decoder_close(struct mp3_decoder *decoder);
void mp3_decoder_report(struct mp3_decoder *decoder);
#endif
