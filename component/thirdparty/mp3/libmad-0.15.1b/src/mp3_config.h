/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef OPENSDK_MP3_CONFIG_H
#define OPENSDK_MP3_CONFIG_H
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#define SIZEOF_INT 4
#define SIZEOF_LONG 4
#define SIZEOF_LONG_LONG 8
#define HAVE_ASSERT_H 1
#define HAVE_LIMITS_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define STDC_HEADERS 1
#define FPM_64BIT
#define OPT_SPEED
_Static_assert(sizeof(int) == 4 && sizeof(long) == 4 && sizeof(long long) == 8,
               "libmad configuration requires the Cortex-M33 ILP32 ABI");
void *opensdk_mad_malloc(size_t bytes);
void *opensdk_mad_calloc(size_t count, size_t bytes);
void opensdk_mad_free(void *ptr);
size_t opensdk_mad_heap_used(void);
size_t opensdk_mad_heap_peak(void);
#define malloc opensdk_mad_malloc
#define calloc opensdk_mad_calloc
#define free opensdk_mad_free
#endif
