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
 * @file    uh_sess.h
 * @brief   Operational Interface for Session Abstract Instances
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uh_core
 * @{
 */

#ifndef _UCI_HOST_SESSION_H_
#define _UCI_HOST_SESSION_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   session manager init
 * @param[in]   agg_sess session
 */
void uh_sess_init(agg_sess_t *agg_sess);

/**
 * @brief   Init and configure a session
 * @param[in]   agg_sess session records
 * @param[in]   id session id
 * @param[in]   cb session callback
 * @param[in]   pnodes a detached pnode which contains commands to init and cfg a session
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_init_cfg_sess(agg_sess_t *agg_sess, uint32_t id, sess_cb_t cb, uci_msg_pnode_t *pnodes);

/**
 * @brief   Add a message pnode which related to session
 * @param[in]   agg_sess session records
 * @param[in]   handle session handle
 * @param[in]   pnodes message pnodes
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_add_sess_pnodes(agg_sess_t *agg_sess, uint32_t handle, uci_msg_pnode_t *pnodes);

/**
 * @brief   init and create a logical link
 * @param[in]   agg_sess session records
 * @param[in]   handle session handle who owns this logical link
 * @param[in]   pnodes a detached pnode which contains commands to init and cfg a logical link
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_crt_cfg_ll(agg_sess_t *agg_sess, uint32_t handle, uci_msg_pnode_t *pnodes);

/**
 * @brief   Add a message pnode which related to logical link
 * @param[in]   agg_sess session records
 * @param[in]   conn_id connection identifier
 * @param[in]   pnodes message pnodes
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_add_ll_pnodes(agg_sess_t *agg_sess, uint32_t conn_id, uci_msg_pnode_t *pnodes);

/**
 * @brief   Data message send to a BYPASS link
 * @param[in]   agg_sess session records
 * @param[in]   handle session handle
 * @param[in]   dest logical address of the application data recipient
 * @param[in]   data data to be sent
 * @param[in]   bytes number of bytes of @p data
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_send_byp_data_pkt(agg_sess_t *agg_sess, uint32_t handle, uint8_t dest[8], uint8_t const *data, uint16_t bytes);

/**
 * @brief   Data message send to a CO/CL link
 * @param[in]   agg_sess session records
 * @param[in]   conn_id connection identifier
 * @param[in]   data data to be sent
 * @param[in]   bytes number of bytes of @p data
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_send_ll_data_pkt(agg_sess_t *agg_sess, uint32_t conn_id, uint8_t const *data, uint16_t bytes);

/**
 * @brief   Find session handles by session id
 * @param[in]   agg_sess session records
 * @param[in]   id session id
 * @param[out]  handles session handles
 * @note    The depth of @p handles must not less than 10 items
 * @note    The @p handles will not be touched if we could not find any session with the same session @p id
 * @return  Number of session handles that share the same session @p id
 */
int32_t uh_sess_find_handles_by_id(agg_sess_t *agg_sess, uint32_t id, uint32_t *handles);

/**
 * @brief   Find session id by session handle
 * @param[in]   agg_sess session records
 * @param[in]   handle session handle
 * @param[out]  id session id
 * @note    The @p id will not be touched if we could not find any session with the same session @p handle
 * @return  Number of session ids that share the same session @p handle
 */
int32_t uh_sess_find_id_by_handle(agg_sess_t *agg_sess, uint32_t handle, uint32_t *id);

/**
 * @brief   Deregister all session slots and logical link slots
 * @param[in]   agg_sess session records
 */
void uh_sess_evict_all(agg_sess_t *agg_sess);

/**
 * @brief   Inform the session manager to deal with the data message
 * @param[in]   agg_sess session records
 * @param[in]   evt event
 * @return  True for the session manager has toke over this evt
 */
bool uh_sess_broker_dmsg_ntf(agg_sess_t *agg_sess, uh_cb_evt_t *evt);

/**
 * @brief   Inform the session manager to deal with the session-related response events
 * @param[in]   agg_sess session records
 * @param[in]   ctx context from the pnode was sent
 * @param[in]   evt event
 * @return  true for the session manager has toke over this evt
 */
bool uh_sess_broker_resp(agg_sess_t *agg_sess, void *ctx, uh_cb_evt_t *evt);

/**
 * @brief   Inform the session manager to deal with the session-related ntf events
 * @param[in]   agg_sess session records
 * @param[in]   ctx context from the pnode was sent
 * @param[in]   evt event
 * @return  True for the session manager has toke over this evt
 */
bool uh_sess_broker_ntf(agg_sess_t *agg_sess, void *ctx, uh_cb_evt_t *evt);

/**
 * @brief   Run session manager
 * @param[in]   agg_sess session records
 */
void uh_kick_sess(agg_sess_t *agg_sess);

#ifdef __cplusplus
}
#endif

#endif // _UCI_HOST_SESSION_H_

/** @} */
