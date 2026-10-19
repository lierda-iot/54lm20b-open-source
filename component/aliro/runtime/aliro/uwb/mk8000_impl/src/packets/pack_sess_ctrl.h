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
 * @file    pack_sess_ctrl.h
 * @brief   Impl the APIs to pack UCI Messages about Session Control
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uci_packets
 * @{
 */

#ifndef _UCI_MSG_PACK_SESS_CTRL_H_
#define _UCI_MSG_PACK_SESS_CTRL_H_

#include "pack_helper.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Start session
 * @param[in]   handle the session handle to be started
 * @note    UWBS first responds to the update request result, and then informs the ranging result through @ref uci_sess_info_ntf_t
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_start(uint32_t handle);

/**
 * @brief   Stop session
 * @param[in]   handle the session handle to be stopped
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_stop(uint32_t handle);

/**
 * @brief   Query the number of ranging count for a specified handle
 * @param[in]   handle the session handle to be queried
 * @note    The query result is described by @ref uci_sess_rng_cnt_t
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_get_rng_count(uint32_t handle);

/**
 * @brief   Create Logical Link for a specified handle
 * @param[in]   handle the session handle to be queried
 * @param[in]   sel link layer mode selector
 * @param[in]   dest 8 bytes logical destination address
 * @param[in]   msdu_set true to set Maximum transmit and receive SDU Size, otherwise ignore
 * @param[in]   tx max sdu size for tx
 * @param[in]   rx max sdu size for rx
 * @note    if in short address mode then each bytes from 2-7 of @p dest shall be set to zero
 * @note    Operation results is descripted by @ref uci_sess_crt_ll_t
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_crt_ll(uint32_t handle, uci_llm_sel_e sel, uint8_t const dest[8],
    bool msdu_set, uci_max_sdu_e tx, uci_max_sdu_e rx);

/**
 * @brief   Close Logical Link for a specified handle
 * @param[in]   conn_id the logical link to be queried
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_cls_ll(uint32_t conn_id);

/**
 * @brief   Get parameters of Logical Link for a specified handle
 * @param[in]   conn_id the logical link to be queried
 * @note    Operation results is descripted by @ref uci_sess_ll_param_t
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_get_ll_param(uint32_t conn_id);

#ifdef __cplusplus
}
#endif

#endif // _UCI_MSG_PACK_SESS_CTRL_H_

/** @} */
