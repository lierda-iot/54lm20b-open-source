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
 * @file    depack_helper.h
 * @brief   Functions to help to depack UCI Messages
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uci_packets
 * @{
 */

#ifndef _UCI_DEPACK_HELPER_H_
#define _UCI_DEPACK_HELPER_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Response/Notification/Data Message handler
 * @param[in]   data4 the start address of payload part of this packet
 * @param[in]   len the length of the payload part
 * @param[out]  out the output of this handle
 */
typedef uint8_t (*uci_depack_handle_t)(uint8_t const *data4, uint16_t len, void *out);

typedef struct {
    uint8_t             id;         /*!< OID for Control messages or DPF for Data Messages */
    uci_depack_handle_t handle;     /*!< handler corresponding to this @p id */
} uci_depack_handle_map_t;

static uci_depack_handle_t uci_find_depack_handle(uci_depack_handle_map_t const *map, uint8_t items, uint8_t id)
{
    for (int32_t i = 0; i < items; i++)
    {
        if (map->id == id)
        {
            return map->handle;
        }

        map++;
    }

    return NULL;
}

#ifdef __cplusplus
}
#endif

#endif // _UCI_DEPACK_HELPER_H_

/** @} */
