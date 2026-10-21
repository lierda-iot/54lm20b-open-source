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
 * @file    uh_internal.h
 * @brief   Define types and interfaces which are exposed to the @ref uh_core
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uh_core
 * @{
 */

#ifndef _UCI_HOST_INTERNAL_H_
#define _UCI_HOST_INTERNAL_H_

#include "../packets/uci_pack.h"
#include "../packets/uci_depack.h"

#include "uh_defs.h"
#include "uh_cfg.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   list iter ops
 */
typedef enum {
    UITER_STOP          = 0,    /*!< Stop iterating */
    UITER_CONTINUE,             /*!< Continue iterating */
} iter_ops_e;

/**
 * @brief   pnode droping types
 */
typedef enum {
    PNODE_BY_IUWBS      = 0,    /*!< by UWBS instance */
    PNODE_BY_CTX,               /*!< by context */
    PNODE_BY_SID,               /*!< by submit id */
} pnode_type_e;

/**
 * @brief   actions to deal with pnodes
 */
typedef enum {
    UA_DO_NOTHING       = 0,    /*!< do nothing */
    UA_SEND_NEXT,               /*!< send next pnode */
    UA_RETRY_CURRENT,           /*!< retry current pnode */
} pkt_act_e;

/**
 * @brief   packet sending FSM
 */
typedef enum {
    PS_IDLE             = 0,    /*!< we are doing nothing */
    PS_SENDING,                 /*!< we are sending one packet */
    PS_SEND_CMPLT               /*!< we are waiting for next move */
} pkt_fsm_e;

/**
 * @brief   Platform packet record
 */
typedef struct {
    void            *next;      /*!< Points to the next block of pending data records */
    uint8_t const   *data;      /*!< Data pending to be processed */
    uint16_t        len;        /*!< Number of bytes of data to be processed */
} plat_pkt_t;

/**
 * @brief   structure of bus instance
 */
typedef struct {
    void            *next;      /*!< points to next bus instance */
    uint32_t        id;         /*!< the bus id */

    mk_list_t       pnodes;     /*!< UCI Messages pending to be sent */
    mk_list_t       miuwbs;     /*!< Stands for Multiple-Internal-UWBS instances */

    uci_msg_pnode_t *fg_pnode;  /*!< front-ground pnode */
    uci_msg_cnode_t *fg_cnode;  /*!< front-ground cnode */
    pkt_fsm_e       pkt_fsm;    /*!< packet FSM */
    struct {
        uint8_t     seg_sent:1; /*!< the segmentation was sent */
        uint8_t     last_seg:1; /*!< last segmentation */
    } f;
} bus_t;

/**
 * @brief   aggregation session
 */
typedef struct {
    mk_list_t   ss;             /*!< Records for thoes sessions that created successfully */
    mk_list_t   lls;            /*!< Records for thoes logical links that created successfully */
    mk_list_t   hng_lls;        /*!< Records for thoes logical links will be deleted later */
} agg_sess_t;

typedef struct {
    void        *next;          /*!< Points to the next UWBS instance on the same bus */
    uwbs_t      uwbs;           /*!< The part of the UWBS instance exposed to the user */
    agg_sess_t  agg_sess;       /*!< aggregation session records */

    mk_list_t   pkt_avail;      /*!< Available spaces that use to record the data submitted by @ref uh_plat_submit_pkt */
    mk_list_t   pkt_reg;        /*!< The data that has been recorded which submitted by @ref uh_plat_submit_pkt */
    plat_pkt_t  pkt_buf[UH_PLAT_PKT_SLOTS];
                                /*!< Buffer used to record data summited by platform */

    uint8_t     *s_buff;        /*!< Buffer to store segmentations */
    uint16_t    s_depth;        /*!< @ref iuwbs_t::s_buff size in bytes */
    uint16_t    s_offset;       /*!< Received UCI Message segmentions in bytes */
    uint16_t    s_ekey;         /*!< Expected response key from UWBS when we reassemble UCI Message segmentations */

    uint32_t    resp_timer;     /*!< Used as guard timer to handle Command/Response timeout event */
    uint32_t    reasm_timer;    /*!< Used as guard timer to handle reassamble segmentations timeout event */
    uint32_t    reset_timer;    /*!< Used as guard timer to handle device status NTF timeout event */

    uci_msg_pnode_t const *pnode;
                                /*!< Points to the last pnode that was sent */

    uint16_t    max_dsize;      /*!< Capability of Max data size */
    uint16_t    max_dpkt_pld;   /*!< Capability of Max data packet payload */

    uint16_t    s_id;           /*!< Global submit id of this UWBS instance */
    uint16_t    e_key;          /*!< Expected key related to @ref iuwbs_t::pnode */
    uint8_t     e_mt;           /*!< Expected message type releate to @ref iuwbs_t::pnode */

    struct {
        uint8_t reset:2;        /*!< Flag used to handle device reset process */
        uint8_t retry:1;        /*!< Flag used to indicate we need to resend last pnode */
        uint8_t acked:1;        /*!< Flag used to indicate we got a expected response */
    } f;

    uci_dev_state_e dev_stat;   /*!< Device state */
} iuwbs_t;

/**
 * @brief   Add a UWBS instance to a specified bus
 * @param[in]   iuwbs UWBS instance
 * @return  Submit result, refer to @ref uh_err_codes_e
 */
extern int32_t uh_bus_add_iuwbs(iuwbs_t *iuwbs);

/**
 * @brief   Add a message pnode to the end of a list
 * @param[in]   iuwbs UWBS instance
 * @param[in]   first first pnode of this detached message pnodes
 * @param[in]   last last pnode of this detached message pnodes
 */
extern void uh_bus_add_pnodes(iuwbs_t *iuwbs, uci_msg_pnode_t *first, uci_msg_pnode_t *last);

/**
 * @brief   Drop messages with match fields
 * @param[in]   iuwbs UWBS instance
 * @param[in]   ptype droping type
 * @param[in]   oper operand
 */
extern void uh_bus_free_pnodes_by(iuwbs_t *iuwbs, pnode_type_e ptype, void *oper);

/**
 * @brief   Drop front-ground pnode if it has the same @p iuwbs
 * @param[in]   iuwbs UWBS instance
 */
extern void uh_bus_free_fg_pnode(iuwbs_t *iuwbs);

/**
 * @brief   Find a specified UWBS instance
 * @param[in]   bid bus id
 * @param[in]   uid uwbs id
 * @return  the specified UWBS instance address
 */
extern iuwbs_t *uh_bus_find_iuwbs(uint32_t bid, uint32_t uid);

/**
 * @brief   Test if the bus is sending a pnode contains a @p id
 * @param[in]   iuwbs UWBS instance
 * @param[in]   ptype testing type
 * @param[in]   id target id
 * @return  true if @p id is match, otherwise return false
 */
extern bool uh_is_sending_pnode(iuwbs_t *iuwbs, pnode_type_e ptype, void *id);

/**
 * @brief   inform the bus that the platform just finished sending a packet
 * @param[in]   bid bus id
 * @param[in]   uid uwbs id
 */
extern void uh_bus_send_cmplt(uint32_t bid, uint32_t uid);

/**
 * @brief   Add message pnodes to the end of a list
 * @param[in]   iuwbs UWBS instance
 * @param[in]   pnodes message pnodes
 * @param[in]   ctx context
 * @param[out]  no_of_segs number of segs in this @p pnodes
 * @note    The @p pnodes will be freed if failed to add to bus
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
extern int32_t uh_uwbs_add_pnodes(iuwbs_t *iuwbs, uci_msg_pnode_t *pnodes, void *ctx, uint16_t *no_of_segs);

/**
 * @brief   Next move for bus manager while the message had been sent
 * @param[in]   iuwbs UWBS instance
 * @return  take a look at @ref pkt_act_e
 */
extern pkt_act_e uh_uwbs_next_move(iuwbs_t *iuwbs);

/**
 * @brief   Thee UWBS instance takes over a packet from platform
 * @param[in]   iuwbs UWBS instance
 * @param[in]   data data to be processed
 * @param[in]   len Number of bytes of data to be processed
 * @return  Submit result, refer to @ref uh_err_codes_e
 */
extern int32_t uh_uwbs_tko_plat_pkt(iuwbs_t *iuwbs, uint8_t const *data, uint16_t len);

/**
 * @brief   Sending started event trigger by bus manager
 * @param[in]   iuwbs UWBS instance
 * @param[in]   pnode message pnode which just just had been sent
 * @param[in]   cnode the last message cnode which just had been sent
 */
extern void uh_uwbs_send_started(iuwbs_t *iuwbs, uci_msg_pnode_t *pnode, uci_msg_cnode_t *cnode);

/**
 * @brief   Sending completed event trigger by bus manager
 * @param[in]   iuwbs UWBS instance
 * @param[in]   pnode message pnode which just just had been sent
 */
extern void uh_uwbs_send_cmplt(iuwbs_t *iuwbs, uci_msg_pnode_t *pnode);

/**
 * @brief   run UWBS manager
 * @param[in]   iuwbs UWBS instance
 * @return  next tick to wakeup
 */
extern uint32_t uh_kick_uwbs(iuwbs_t *iuwbs);

/**
 * @brief   list iterator
 * @param[in]   list the list to be iterated
 * @param[in]   cb the callback to handle the items from this @p list
 * @param[in]   ... any thing you want
 * @return the item while stop iterating
 */
void *uh_list_iter(mk_list_t *list, iter_ops_e(*cb)(mk_list_t *list, void *item, va_list vl), ...);

/**
 * @brief   free a detached message pnodes
 * @param[in]   pnodes the message nodes that pending to be reclaim
 */
void uh_free_detch_pnodes(uci_msg_pnode_t *pnodes);

/**
 * @brief   free all messages with match fields
 * @param[in]   pnodes a list that occupy the @p pnode
 * @param[in]   iuwbs the message pnodes belongs to
 * @param[in]   ptype droping type
 * @param[in]   oper operand
 */
void uh_free_pnodes_by(mk_list_t *pnodes, iuwbs_t *iuwbs, pnode_type_e ptype, void *oper);

/**
 * @brief   calc the elapse time
 * @param[in]   now now
 * @param[in]   begin the time mark
 * @return time difference
 */
uint32_t uh_calc_diff(uint32_t now, uint32_t begin);

/**
 * @brief   request to get called
 */
void uh_req_to_sche(void);

/**
 * @brief   test if pending to get called
 * @return  true for pending otherwise not
 */
bool uh_is_pending_to_sche(void);

#ifdef __cplusplus
}
#endif

#endif // _UCI_HOST_INTERNAL_H_

/** @} */
