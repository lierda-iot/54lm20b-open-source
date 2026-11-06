/* SPDX-License-Identifier: Apache-2.0 */
#ifndef CODEC_MP3_PLAYBACK_H
#define CODEC_MP3_PLAYBACK_H
#include "pcm_store.h"
/* Caller has verified the committed file CRC. */
int mp3_playback_run(const struct pcm_info *info);
#endif
