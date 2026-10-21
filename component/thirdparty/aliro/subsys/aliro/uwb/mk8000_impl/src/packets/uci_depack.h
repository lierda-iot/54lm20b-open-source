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
 * @file    uci_depack.h
 * @brief   Impl the APIs to depack UCI Messages
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uci_packets
 * @{
 */

#ifndef _UCI_MSG_DEPACK_H_
#define _UCI_MSG_DEPACK_H_

#include "packets_defs.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Validate if @p data points to a reasonable packet
 * @param[in]   data buffer pendings to be validated
 * @param[in]   bytes bytes of @p data
 * @return Drop counts
 *  @retval 1 the first byte of @p data is not a correct data
 *  @retval 2 the scond byte of @p data is not a correct data
 *  @retval 0 the first two bytes of @p data are correct
*/
uint16_t uci_vfy_pkt_hdr_roughly(uint8_t const *data, uint16_t bytes);

/**
 * @brief   Validate if @p data points to a reasonable packet
 * @param[in]   data buffer pendings to be validated
 * @param[in]   bytes bytes of @p data
 * @return  greater than zero means this is a valid packet, otherwise is a invalid packet
 */
uint16_t uci_vfy_pkt_bdy_roughly(uint8_t const *data, uint16_t bytes);

/**
 * @brief   Depack response messages
 * @param[in]   data response data from UWBS
 * @param[in]   len length of response data in bytes
 * @param[out]  aret API execution status includes response from UWBS
 * @return  process result, refer to @ref uci_stat_e
*/
extern uint8_t uci_depack_resp_msg(uint8_t const *data, uint16_t len, uci_uwbs_resp_t *aret);

/**
 * @brief   Depack notification messages
 * @param[in]   data notification data from UWBS
 * @param[in]   len length of notification data in bytes
 * @param[out]  ntf event to be notified
 * @return  process result, refer to @ref uci_stat_e
*/
extern uint8_t uci_depack_ntf_msg(uint8_t const *data, uint16_t len, uci_uwbs_ntf_t *ntf);

/**
 * @brief   Depack data packet
 * @param[in]   data data from UWBS
 * @param[in]   len length of data in bytes
 * @param[out]  dmsg data message to be notified
 * @return  process result, refer to @ref uci_stat_e
*/
extern uint8_t uci_depack_data_msg(uint8_t const *data, uint16_t len, uci_uwbs_dmsg_t *dmsg);

#ifdef __cplusplus
}
#endif

#endif // _UCI_MSG_DEPACK_H_

/** @} */
