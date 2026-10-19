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
 * @file    pack_helper.h
 * @brief   Functions to help to pack UCI Messages
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uci_packets
 * @{
 */

#ifndef _UCI_PACK_HELPER_H_
#define _UCI_PACK_HELPER_H_

#include "packets_defs.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef UCI_BUILD_MAX_STACK_BUF
    #define UCI_BUILD_MAX_STACK_BUF 256 /*!< The buffer which is being used to construct or build UCI Messages */
#endif

/**
 * @brief   Child node of UCI Message segmentation
 */
typedef struct {
    void            *next;      /*!< Poinits to next @ref uci_msg_cnode_t in the list */
    uint16_t        len;        /*!< Length of this message in bytes */
    uint8_t const   *dump;      /*!< Points to this message itself */
} uci_msg_cnode_t;

/**
 * @brief   Parent node of UCI packets
 */
typedef struct {
    void        *next;      /*!< Poinits to next @ref uci_msg_pnode_t in the list */
    void        *iuwbs;     /*!< Identify which UWBS instance this message belongs to */
    void        *ctx;       /*!< Context used by UWBS instance */
    uint16_t    s_id;       /*!< Submit id */
    mk_list_t   cnodes;     /*!< List to link all segmentations together */
} uci_msg_pnode_t;

/**
 * @brief   Build a control packet
 * @param[in]   cmd UCI command
 * @param[in]   data payload of command
 * @param[in]   bytes number of bytes of payload
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_pack_ctrl_pkt(uint16_t cmd, uint8_t const *data, uint16_t bytes);

/**
 * @brief   Data message send to a BYPASS link
 * @param[in]   conn_id connection identifier
 * @param[in]   dest destination address
 * @param[in]   seq_num data sequence number
 * @param[in]   bndry maximum payload in a data packet
 * @param[in]   data data to be sent
 * @param[in]   bytes number of bytes of @p data
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_pack_byp_data_pkt(uint32_t conn_id, uint8_t dest[8], uint16_t seq_num,
        uint16_t bndry, uint8_t const *data, uint16_t bytes);

/**
 * @brief   Data message send to a CO/CL link
 * @param[in]   conn_id connection identifier
 * @param[in]   seq_num data sequence number
 * @param[in]   bndry maximum payload in a data packet
 * @param[in]   data data to be sent
 * @param[in]   bytes number of bytes of @p data
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_pack_ll_data_pkt(uint32_t conn_id, uint16_t seq_num, uint16_t bndry, uint8_t const *data, uint16_t bytes);

/**
 * @brief   Build parameter in TLV format
 * @param[in]   tag tag of parameter
 * @param[in]   len length of this parameter
 * @param[in]   val value of this parameter
 * @param[out]  buf packet in TLV fromat
 * @param[in]   n available room in bytes of @p buf
 * @return  size of TLV in bytes
 */
uint16_t uci_pack_tlv(uint16_t tag, uint8_t len, uint8_t const *val, uint8_t *buf, uint16_t n);

/**
 * @brief   Parse parameters list in TLV format
 * @param[in]   num number of parameters
 * @param[in]   data points to be parsed
 * @param[in]   len bytes to be parsed
 * @param[in]   callback callback
 * @return  parsing result, refer to @ref uci_stat_e
 */
int32_t uci_parse_tlvs(uint16_t num, uint8_t const *data, uint32_t len, void (*callback)(uci_param_tlv_t *tlv));

/**
 * @brief   Extract Tags list from TLVs items
 * @param[in]   tlvs tlv items
 * @param[in]   tlen bytes of @p tlvs
 * @param[out]  tags tags list
 * @param[in]   n available room in bytes of @p tags
 * @return      number of tags in the @p tlvs
 */
uint16_t uci_fetch_tags_from_tlvs(uint8_t const *tlvs, uint16_t tlen, uint8_t *tags, uint16_t n);

#ifdef __cplusplus
}
#endif

#endif // _UCI_PACK_HELPER_H_

/** @} */
