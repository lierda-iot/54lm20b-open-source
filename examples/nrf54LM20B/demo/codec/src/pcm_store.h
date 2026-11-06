/* SPDX-License-Identifier: Apache-2.0 */
#ifndef PCM_STORE_H
#define PCM_STORE_H
#include <stddef.h>
#include <stdint.h>

struct pcm_info {
    uint32_t length, crc32;
};

/* One raw 16 kHz, signed LE16, mono recording. Negative errno on failure.
 * begin invalidates the previous song. finish publishes a valid header only
 * after CRC verification of the entire data read back from Flash.
 */
int pcm_store_init(void);
uint32_t pcm_store_capacity(void);
int pcm_store_info(struct pcm_info *info);
/* Read raw mono PCM within the data partition. No erase or programming.
 * Playback must additionally limit reads to the committed song length.
 */
int pcm_store_read(uint32_t offset, void *data, size_t length);
int pcm_store_verify(const struct pcm_info *info);
int pcm_store_begin(const struct pcm_info *info);
int pcm_store_append(uint32_t offset, const uint8_t *data, size_t length);
int pcm_store_finish(void);
void pcm_store_abort(void);
uint32_t pcm_store_offset(void);

#endif
