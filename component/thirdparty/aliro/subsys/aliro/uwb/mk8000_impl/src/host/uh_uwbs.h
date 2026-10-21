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
 * @defgroup uh_core Core
 * @brief   The core logic of this UCI Host library
 * @{
 * @ingroup uci_host
 * @{
 * @file    uh_uwbs.h
 * @brief   Operational Interface for UWBS Abstract Instances
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 */

#ifndef _UCI_HOST_UWBS_H_
#define _UCI_HOST_UWBS_H_

#include "uh_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Create a UWBS instance
 * @param[in]   bid bus id
 * @param[in]   uid uwbs idtes
 * @param[in]   cb callback to deal with events related with @ref GID_CORE
 * @return  create result
 *  @retval NULL failed to create, check    \n
 *              - whether the parameters are legal
 *              - whether the dynamic memory enough
 *  @retval !NULL created successfully
 */
uwbs_t *uh_uwbs_create(uint32_t bid, uint32_t uid, uwbs_cb_t cb);

/**
 * @brief   Reset the UWBS instance
 * @param[in]   uwbs UWBS instance
 * @param[in]   code reset type, only 0
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_uwbs_dev_reset(uwbs_t *uwbs, uint8_t code);

/**
 * @brief   Assign static buffer to reassemble UCI Message segmentations for specified UWBS
 * @param[in]   uwbs UWBS instance that needs to receive long packet
 * @param[in]   s_buff buffer to store segmentations
 * @param[in]   s_depth buffer size in bytes
 * @note    No need to call this API if you are sure the specified UWBS never sends UCI Message that exceeded 259 bytes
 *           - If you do NOT call this API, UCI Host will drop evey packet that it's PBF is not 0 \n
 *          - @p s_buff must be a static buffer and can be changed by UCI Host anytime
 *          - @p s_buff must points to a 32-bit aligned address
 *          - @p s_depth must big enough to store the maximum of UCI Message
 * @return  Return the request result, refer to @ref uh_err_codes_e
*/
int32_t uh_uwbs_assign_reasm_buf(uwbs_t *uwbs, uint32_t *s_buff, uint16_t s_depth);

/**
 * @brief   Add message pnode which is nothing about session
 * @param[in]   uwbs UWBS instance
 * @param[in]   pnodes message pnodes
 * @param[in]   ctx context
 * @note    The @p pnodes will be freed if failed to add to bus
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_uwbs_add_non_sess_pnodes(uwbs_t *uwbs, uci_msg_pnode_t *pnodes, void *ctx);

/**
 * @brief   init and configure a session
 * @param[in]   uwbs UWBS instance
 * @param[in]   id session id
 * @param[in]   cb session callback
 * @param[in]   pnodes a detached pnode which contains commands to init and cfg a session
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_uwbs_sess_init(uwbs_t *uwbs, uint32_t id, sess_cb_t cb, uci_msg_pnode_t *pnodes);

/**
 * @brief   Add a message pnode which related to session
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle session handle
 * @param[in]   pnodes message pnodes
 * @note    The @p pnodes will be freed if failed to add to bus
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_uwbs_add_sess_pnodes(uwbs_t *uwbs, uint32_t handle, uci_msg_pnode_t *pnodes);

/**
 * @brief   init and configure a logical link
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle session handle who owns this logical link
 * @param[in]   pnodes a detached pnode which contains commands to init and cfg a logical link
 * @note    The @p pnodes will be freed if failed to add to bus
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_uwbs_sess_crt_ll(uwbs_t *uwbs, uint32_t handle, uci_msg_pnode_t *pnodes);

/**
 * @brief   Add a message pnode which related to logical link
 * @param[in]   uwbs UWBS instance
 * @param[in]   conn_id connection identifier
 * @param[in]   pnodes message pnodes
 * @note    The @p pnodes will be freed if failed to add to bus
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_uwbs_add_ll_pnodes(uwbs_t *uwbs, uint32_t conn_id, uci_msg_pnode_t *pnodes);

/**
 * @brief   Data message send to a BYPASS link
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle session handle
 * @param[in]   dest logical address of the application data recipient
 * @param[in]   data data to be sent
 * @param[in]   bytes number of bytes of @p data
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_uwbs_send_byp_data_pkt(uwbs_t *uwbs, uint32_t handle, uint8_t dest[8], uint8_t const *data, uint16_t bytes);

/**
 * @brief   Data message send to a CO/CL link
 * @param[in]   uwbs UWBS instance
 * @param[in]   conn_id connection identifier
 * @param[in]   data data to be sent
 * @param[in]   bytes number of bytes of @p data
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_uwbs_send_ll_data_pkt(uwbs_t *uwbs, uint32_t conn_id, uint8_t const *data, uint16_t bytes);

/**
 * @brief   Find session handles by session id
 * @param[in]   uwbs UWBS instance
 * @param[in]   id session id
 * @param[out]  handles session handles
 * @note    The depth of @p handles must not less than 10 items
 * @note    The @p handles will not be touched if we could not find any session with the same session @p id
 * @return  Number of session handles that share the same session @p id
 */
int32_t uh_uwbs_sess_id_to_handles(uwbs_t *uwbs, uint32_t id, uint32_t *handles);

/**
 * @brief   Find session id by session handle
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle session handle
 * @param[out]  id session id
 * @note    The @p id will not be touched if we could not find any session with the same session @p handle
 * @return  Number of session ids that share the same session @p handle
 */
int32_t uh_uwbs_sess_handle_to_id(uwbs_t *uwbs, uint32_t handle, uint32_t *id);

/**
 * @brief   Get status of UWBS instance
 * @param[in]   uwbs UWBS instace
 * @return  The status
 */
uci_dev_state_e uh_uwbs_get_state(uwbs_t *uwbs);

/**
 * @brief   this is a weak version of function to catch reassemble events
 * @param[in]   uwbs UWBS instance
 * @param[in]   stat reassemble event
 * @warning The platform must override this function
 */
void uh_tko_reasm_evt(uwbs_t *uwbs, uh_reasm_stat_t *stat);

#ifdef __cplusplus
}
#endif

#endif // _UCI_HOST_UWBS_H_

/** @} */
/** @} */
