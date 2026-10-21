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
 * @file    types_data_msg.h
 * @brief   Impl the data types used to utilize the data transfer features
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uci_types
 * @{
 */

#ifndef _UCI_TYPES_DATA_MSG_H_
#define _UCI_TYPES_DATA_MSG_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Bypass Data message
 */
typedef struct {
    uint32_t    handle;         /*!< session handle */
    uint8_t     status;         /*!< @ref uci_stat_e */
    uint8_t const (*src)[8];    /*!< Logical address of the sender of the application data */
    uint16_t    seq_num;        /*!< Data sequence number */
    uint16_t    data_len;       /*!< Length of the application data field */
    uint8_t const *data;        /*!< Application data payload */
} uci_byp_dmsg_t;

/**
 * @brief   CL/CO Data message
 */
typedef struct {
    uint32_t    conn_id;        /*!< Identifier specific for the created link */
    uint16_t    seq_num;        /*!< Data sequence number */
    uint16_t    data_len;       /*!< Length of the application data field */
    uint8_t const *data;        /*!< Application data payload */
} uci_ll_dmsg_t;

#ifdef __cplusplus
}
#endif

#endif // _UCI_TYPES_DATA_MSG_H_

/** @} */
