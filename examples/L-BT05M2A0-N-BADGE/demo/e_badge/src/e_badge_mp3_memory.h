/* SPDX-License-Identifier: Apache-2.0 */
#ifndef E_BADGE_MP3_MEMORY_H
#define E_BADGE_MP3_MEMORY_H
#include <stddef.h>

/** Bind the exclusive audio workspace before decoding. No allocation may be
 * outstanding; the owner must retain it until the decoder frees all blocks.
 * This is an application hook, not an extension to libmad's public headers. */
int music_player_decoder_heap_bind(void *buffer, size_t bytes);
#endif
