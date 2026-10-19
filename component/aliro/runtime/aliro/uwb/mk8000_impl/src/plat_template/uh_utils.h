/*
 * Copyright (c) 2019-2026 Beijing Hanwei Innovation Technology Ltd. Co. and
 * its subsidiaries and affiliates (collectly called MKSEMI).
 *
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 *    this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form, except as embedded into an MKSEMI
 *    integrated circuit in a product or a software update for such product,
 *    must reproduce the above copyright notice, this list of conditions and
 *    the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of MKSEMI nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * 4. This software, with or without modification, must only be used with a
 *    MKSEMI integrated circuit.
 *
 * 5. Any software provided in binary form under this license must not be
 *    reverse engineered, decompiled, modified and/or disassembled.
 *
 * THIS SOFTWARE IS PROVIDED BY MKSEMI "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY, NONINFRINGEMENT, AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL MKSEMI OR CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/**
 * @file    uh_utils.h
 * @brief   Macros used to pack and pack data in little-endian
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uh_port
 * @{
 */

#ifndef _UCI_HOST_UTILS_H_
#define _UCI_HOST_UTILS_H_

#include <stdint.h>
#include <float.h>
#include <stddef.h>

/**
 * @brief   Decoding a uint16 value
 * @param[in]   ptr buffer where the encoded data is stored
 * @return  Decoded value of type uint16_t
 */
#define uint16_decode_le(ptr)      ((uint16_t)(*(ptr) | (*((ptr) + 1) << 8)))

/**
 * @brief   Decoding a int16 value
 * @param[in]   ptr buffer where the encoded data is stored
 * @return  Decoded value of type int16_t
 */
#define int16_decode_le(ptr)       (int16_t)uint16_decode_le(ptr)

/**
 * @brief   Decoding a uint32 value
 * @param[in]   ptr buffer where the encoded data is stored
 * @return  Decoded value of type uint32_t
 */
#define uint32_decode_le(ptr)      ((uint32_t)(*(ptr) | (*((ptr) + 1) << 8) | (*((ptr) + 2) << 16) | (*((ptr) + 3) << 24)))

/**
 * @brief   Decoding a int32 value
 * @param[in]   ptr buffer where the encoded data is stored
 * @return  Decoded value of type int32_t
 */
#define int32_decode_le(ptr)       (int32_t)uint32_decode_le(ptr)

/**
 * @brief   Decoding a uint64 value
 * @param[in]   ptr buffer where the encoded data is stored
 * @return  Decoded value of type uint64_t
 */
#define uint64_decode_le(ptr)      (((uint64_t)*(ptr) | ((uint64_t)*((ptr) + 1) << 8) | ((uint64_t)*((ptr) + 2) << 16) | ((uint64_t)*((ptr) + 3) << 24) | \
                                    ((uint64_t)*((ptr) + 4) << 32) | ((uint64_t)*((ptr) + 5) << 40) | ((uint64_t)*((ptr) + 6) << 48) | ((uint64_t)*((ptr) + 7) << 56)))

/**
 * @brief   Decoding a int64 value
 * @param[in]   ptr buffer where the encoded data is stored
 * @return  Decoded value of type uint64_t
 */
#define int64_decode_le(ptr)      (int64_t)uint64_decode_le(ptr);
/**
 * @brief   Decoding a single float value
 * @param[in]   ptr buffer where the encoded data is stored
 * @return  Decoded value of type float
 */
#define float_decode_le(ptr)       (float)uint32_decode_le(ptr)

/**
 * @brief   Encoding a uint16 value in little-endian format
 * @param[in]   v value to be encoded
 * @param[out]  p buffer where the encoded data will be written
 */
#define uint16_encode_le(v, p)  ((p)[0] = (v) & 0xFF, (p)[1] = ((v) >> 8) & 0xFF)

/**
 * @brief   Encoding a int16 value in little-endian format
 * @param[in]   v value to be encoded
 * @param[out]  p buffer where the encoded data will be written
 */
#define int16_encode_le(v, p)  uint16_encode_le(v, p)

/**
 * @brief   Encoding a uint32 value in little-endian format
 * @param[in]   v value to be encoded
 * @param[out]  p buffer where the encoded data will be written
 */
#define uint32_encode_le(v, p)  ((p)[0] = (v) & 0xFF, (p)[1] = ((v) >> 8) & 0xFF, (p)[2] = ((v) >> 16) & 0xFF, (p)[3] = ((v) >> 24) & 0xFF)

/**
 * @brief   Encoding a int32 value in little-endian format
 * @param[in]   v value to be encoded
 * @param[out]  p buffer where the encoded data will be written
 */
#define int32_encode_le(v, p)  uint32_encode_le(v, p)

/**
 * @brief   Encoding a uint64 value in little-endian format
 * @param[in]   v value to be encoded
 * @param[out]  p buffer where the encoded data will be written
 */
#define uint64_encode_le(v, p)  ((p)[0] = (v) & 0xFF, (p)[1] = ((v) >> 8) & 0xFF, (p)[2] = ((v) >> 16) & 0xFF, (p)[3] = ((v) >> 24) & 0xFF, \
                                (p)[4] = ((v) >> 32) & 0xFF, (p)[5] = ((v) >> 40) & 0xFF, (p)[6] = ((v) >> 48) & 0xFF, (p)[7] = ((v) >> 56) & 0xFF)

                                /**
 * @brief   Encoding a int64 value in little-endian format
 * @param[in]   v value to be encoded
 * @param[out]  p buffer where the encoded data will be written
 */
#define int64_encode_le(v, p)  uint64_encode_le(v, p)

/**
 * @brief   Get the first addres for a given type struct
 * @param[in]   ptr address of the member of this struct
 * @param[in]   type type of struct
 * @param[in]   member name of the member of this struct
 * @return  first addres of this struct
 */
#ifndef CONTAINER_OF
#define CONTAINER_OF(ptr, type, member) ((type *)(void *)((char *)(ptr) - offsetof(type, member)))
#endif

/**
 * @brief   Get number of items of a given array
 * @param[in]   arr array
 * @return  number of items
 */
#ifndef ARRAY_SIZE
#define ARRAY_SIZE(arr)     (sizeof(arr) / sizeof(arr[0]))
#endif

#endif // _UCI_HOST_UTILS_H_

/** @} */
