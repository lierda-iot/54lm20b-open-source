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

#include "uh_uwbs.h"
#include "uh_sess.h"

#define DISTRUST_UPPER_LAYER    1

#if (DISTRUST_UPPER_LAYER == 1)
    #define ABT_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, ret)  do {          \
            if (uh_bus_find_iuwbs(uwbs->bid, uwbs->uid) != iuwbs) { \
                return ret;                                         \
            }                                                       \
        } while (0)

    #define ABT_AND_CLEAN_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, clean, ret)   do {    \
            if (uh_bus_find_iuwbs(uwbs->bid, uwbs->uid) != iuwbs) {             \
                clean;                                                          \
                return ret;                                                     \
            }                                                                   \
        } while (0)
#else
    #define ABT_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, ret)
    #define ABT_AND_CLEAN_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, clean, ret)
#endif

#define RECLAIM_ALL_RESOURCE(iuwbs) do {                                \
        uh_sess_evict_all(&iuwbs->agg_sess);                            \
        uh_bus_free_pnodes_by(iuwbs, PNODE_BY_IUWBS, (void *)iuwbs);    \
        uh_bus_free_fg_pnode(iuwbs);                                    \
    } while (0)

typedef enum {
    RFSM_NO_NEED    = 0,
    RFSM_OVERFLOW,
    RFSM_CONTIUNE,
    RFSM_DONE,
} reasm_fsm_e;

static void reasm_abort_and_inform(iuwbs_t *iuwbs, int32_t status, uint16_t key)
{
    iuwbs->s_offset = 0;
    iuwbs->s_ekey = 0;

    uh_reasm_stat_t rsn = {
        .status = status,
        .key = key,
    };

    uh_tko_reasm_evt(&iuwbs->uwbs, &rsn);
}

static reasm_fsm_e reasm_msg_segs(iuwbs_t *iuwbs, uint8_t const *data, uint16_t len)
{
    uint8_t pbf = CTRL_PKT_PBF(data[0]);
    if ((pbf == 0) && (iuwbs->s_offset == 0))
    {
        return RFSM_NO_NEED;
    }

    int32_t remain = iuwbs->s_depth - iuwbs->s_offset;

    if ((iuwbs->s_buff == NULL) || (remain < len))
    {
        UH_TRACE5("uwbs:[%u:%u] s_buff is too small available:[%u] remain:[%u] need:[%u], drop",
            iuwbs->uwbs.bid, iuwbs->uwbs.uid, iuwbs->s_depth, remain, len);
        reasm_abort_and_inform(iuwbs, UEC_REASM_OVERFLOW, iuwbs->s_ekey);

        return RFSM_OVERFLOW;
    }

    uint16_t key;
    if (PKT_MT(data[0]) == MT_DATA)
    {
        key = DATA_PKT_DPF(data[0]);
    }
    else
    {
        key = CTRL_PKT_RESP_2_KEY(data[0], data[1]);
    }

    if (iuwbs->s_ekey != key)
    {
        UH_TRACE4("uwbs:[%u:%u] receive new msg:[0x%x] and replace the old one:[0x%x], drop",
            iuwbs->uwbs.bid, iuwbs->uwbs.uid, key, iuwbs->s_ekey);
        reasm_abort_and_inform(iuwbs, UEC_REASM_INCMPLT, iuwbs->s_ekey);
    }

    iuwbs->s_ekey = key;

    if (iuwbs->s_offset == 0)
    {
        memcpy(&iuwbs->s_buff[iuwbs->s_offset], data, len);
        iuwbs->s_offset += len;
    }
    else
    {
        // remove the duplicated header part
        memcpy(&iuwbs->s_buff[iuwbs->s_offset], &data[PKT_HDR_LEN], len - PKT_HDR_LEN);
        iuwbs->s_offset += len - PKT_HDR_LEN;

        // update payload length of header
        PKT_SET_PLD_LEN(iuwbs->s_offset - PKT_HDR_LEN, iuwbs->s_buff);
    }

    return (pbf == 0) ? RFSM_DONE : RFSM_CONTIUNE;
}

static void broker_general_evts(iuwbs_t *iuwbs, uh_cb_evt_t *evt)
{
    if ((evt->type == UH_CB_EVT_NTF) && (evt->status == STATUS_OK))
    {
        uci_uwbs_ntf_t const *ntf = evt->u.ntf;
        if (evt->whoami == UCI_CORE_GENERIC_ERROR_NTF)
        {
            iuwbs->f.retry = (ntf->ger_err.status == STATUS_UCI_MESSAGE_RETRY);
            if (iuwbs->f.retry)
            {
                iuwbs->pnode = NULL;
            }
        }
        else if (evt->whoami == UCI_CORE_DEVICE_STATE_NTF)
        {
            if (iuwbs->f.reset == 2)
            {
                iuwbs->f.reset = 0;
            }

            iuwbs->dev_stat = ntf->dev_stat.state;
            if (iuwbs->dev_stat == DEV_STATE_ERROR)
            {
                RECLAIM_ALL_RESOURCE(iuwbs);
            }
        }
    }
    else if ((evt->type == UH_CB_EVT_IRET) && (evt->status != STATUS_PKT_NOT_EXPECTED))
    {
        iuwbs->f.acked = 1;
        iuwbs->pnode = NULL;

        if (evt->whoami == UCI_CORE_DEVICE_RESET_RSP)
        {
            iuwbs->f.reset = 2;
            iuwbs->dev_stat = DEV_STATE_UNKNOWN;
            iuwbs->reset_timer = uh_get_tick();

            RECLAIM_ALL_RESOURCE(iuwbs);
        }
        else if (evt->whoami == UCI_CORE_GET_CAPS_INFO_RSP)
        {
            const uci_dev_caps_t *caps = &evt->u.resp->caps_info;
            iuwbs->max_dsize = caps->max_msg_size;
            iuwbs->max_dpkt_pld = caps->max_pkt_size;
        }
    }

    // for now we forward all kinds of events to upper layer
    uwbs_t *uwbs = &iuwbs->uwbs;
    uwbs->cb(uwbs, evt);
}

static void disp_ack_timeout_evt(iuwbs_t *iuwbs)
{
    iuwbs->dev_stat = DEV_STATE_ERROR;

    uwbs_t *uwbs = &iuwbs->uwbs;
    UH_TRACE3("uwbs:[%u:%u] get response of key[0x%x] timeout", uwbs->bid, uwbs->uid, iuwbs->e_key);

    uh_cb_evt_t evt;
    if (iuwbs->pnode != NULL)
    {
        evt.status = STATUS_COMM_TIMEOUT;

        bool tookover = false;

        if (iuwbs->e_mt == MT_DATA)
        {
            UH_ASSERT((iuwbs->e_key == DATA_MESSAGE_SND) || (iuwbs->e_key == LL_DATA_MESSAGE_SND),
                "uwbs:[%u:%u] dpf:[%u] is not expected", uwbs->bid, uwbs->uid, iuwbs->e_key);

            evt.type = UH_CB_EVT_NTF;
            evt.whoami = UCI_SESSION_DATA_CREDIT_NTF;
            evt.u.ntf = NULL;
            tookover = uh_sess_broker_ntf(&iuwbs->agg_sess, iuwbs->pnode->ctx, &evt);
        }
        else
        {
            evt.type = UH_CB_EVT_IRET;
            evt.whoami = iuwbs->e_key;
            evt.u.resp = NULL;

            uint8_t gid = (iuwbs->e_key >> 8) & 0x0F;
            if ((gid == GID_SESSION_CFG) || (gid == GID_SESSION_CTRL))
            {
                if ((iuwbs->e_key & 0x003F) != OID_SESSION_GET_COUNT)
                {
                    tookover = uh_sess_broker_resp(&iuwbs->agg_sess, iuwbs->pnode->ctx, &evt);
                }
            }
        }

        if (!tookover)
        {
            iuwbs->uwbs.cb(&iuwbs->uwbs, &evt);
        }
    }

    RECLAIM_ALL_RESOURCE(iuwbs);

    iuwbs->s_offset = 0;
    iuwbs->s_ekey = 0;
    iuwbs->pnode = NULL;
    iuwbs->f.reset = 0;
    iuwbs->f.retry = 0;
    iuwbs->f.acked = 0;

    uh_recov_from_timeout(uwbs->bid, uwbs->uid);

    // inform the UL that we are encountered an unrecoverable error
    uci_dev_stat_ntf_t stat_ntf = {
        .state = DEV_STATE_ERROR,
    };

    evt.type = UH_CB_EVT_NTF;
    evt.whoami = UCI_CORE_DEVICE_STATE_NTF;
    evt.status = STATUS_OK;
    evt.u.ntf = (uci_uwbs_ntf_t const *)&stat_ntf;
    uwbs->cb(uwbs, &evt);
}

static void disp_data_msg(iuwbs_t *iuwbs, uint8_t const *data, uint16_t len)
{
    uwbs_t *uwbs = &iuwbs->uwbs;

    uh_cb_evt_t evt;
    uint32_t dump[UH_MAX_PARSE_DUMP_BUF / sizeof(uint32_t)];

    evt.type = UH_CB_EVT_DATA;
    evt.whoami = DATA_PKT_DPF(data[0]);
    evt.u.dmsg = (uci_uwbs_dmsg_t const *)&dump[0];
    evt.status = uci_depack_data_msg(data, len, (uci_uwbs_dmsg_t *)evt.u.dmsg);
    UH_TRACE5("uwbs:[%u:%u] dmsg:[0x%x] status:[0x%x] len:[%u]", uwbs->bid, uwbs->uid, evt.whoami, evt.status, len);

    bool took_over = uh_sess_broker_dmsg_ntf(&iuwbs->agg_sess, &evt);
    if (!took_over)
    {
        UH_ASSERT(0, "uwbs:[%u:%u] can not find a valid sess_cb for dmsg:[0x%x]", uwbs->bid, uwbs->uid, evt.whoami);
        uwbs->cb(uwbs, &evt);
    }
}

static void disp_ntf_msg(iuwbs_t *iuwbs, uint8_t const *data, uint16_t len)
{
    uwbs_t *uwbs = &iuwbs->uwbs;
    bool took_over = false;

    uh_cb_evt_t evt;
    uint32_t dump[UH_MAX_PARSE_DUMP_BUF / sizeof(uint32_t)];

    evt.type = UH_CB_EVT_NTF;
    evt.whoami = CTRL_PKT_RESP_2_KEY(data[0], data[1]);
    evt.u.ntf = (uci_uwbs_ntf_t const *)&dump[0];
    evt.status = uci_depack_ntf_msg(data, len, (uci_uwbs_ntf_t *)evt.u.ntf);
    UH_TRACE5("uwbs:[%u:%u] ntf:[0x%x] status:[0x%x] len:[%u]", uwbs->bid, uwbs->uid, evt.whoami, evt.status, len);
    uint8_t gid = CTRL_PKT_GID(data[0]);
    if ((gid == GID_SESSION_CFG) || (gid == GID_SESSION_CTRL))
    {
        took_over = uh_sess_broker_ntf(&iuwbs->agg_sess, iuwbs->pnode->ctx, &evt);
        UH_ASSERT(took_over, "uwbs:[%u:%u] can not find a valid sess_cb for ntf:[0x%x]", uwbs->bid, uwbs->uid, evt.whoami);

        if (evt.whoami == UCI_SESSION_DATA_CREDIT_NTF)
        {
            iuwbs->f.acked = 1;
            iuwbs->pnode = NULL;
        }
    }

    if (!took_over)
    {
        broker_general_evts(iuwbs, &evt);
    }
}

static void disp_resp_msg(iuwbs_t *iuwbs, uint8_t const *data, uint16_t len)
{
    uwbs_t *uwbs = &iuwbs->uwbs;
    bool took_over = false;

    uint16_t key_wo_pbf = CTRL_PKT_RESP_2_KEY(data[0], data[1]);
    if (iuwbs->e_key != key_wo_pbf)
    {
        UH_TRACE4("uwbs:[%u:%u] resp unexpect key:[0x%x:0x%x], drop", uwbs->bid, uwbs->uid, iuwbs->e_key, key_wo_pbf);
        return ;
    }

    uh_cb_evt_t evt;
    uint32_t dump[UH_MAX_PARSE_DUMP_BUF / sizeof(uint32_t)];

    evt.type = UH_CB_EVT_IRET;
    evt.whoami = key_wo_pbf;
    evt.u.resp = (uci_uwbs_resp_t const *)&dump[0];
    evt.status = uci_depack_resp_msg(data, len, (uci_uwbs_resp_t *)evt.u.resp);
    UH_TRACE5("uwbs:[%u:%u] resp:[0x%x] status:[0x%x] len:[%u]", uwbs->bid, uwbs->uid, key_wo_pbf, evt.status, len);

    uint8_t gid = CTRL_PKT_GID(data[0]);
    if ((gid == GID_SESSION_CFG) || (gid == GID_SESSION_CTRL))
    {
        if (CTRL_PKT_OID(data[1]) != OID_SESSION_GET_COUNT)
        {
            took_over = uh_sess_broker_resp(&iuwbs->agg_sess, iuwbs->pnode->ctx, &evt);
            UH_ASSERT(took_over, "uwbs:[%u:%u] can not find a valid sess_cb for resp:[0x%x]", uwbs->bid, uwbs->uid, evt.whoami);
        }
    }

    if (took_over)
    {
        iuwbs->f.acked = 1;
        iuwbs->pnode = NULL;
    }
    else
    {
        broker_general_evts(iuwbs, &evt);
    }
}

static void disp_msg(iuwbs_t *iuwbs, uint8_t const *data, uint16_t len)
{
    uint8_t mt = PKT_MT(data[0]);
    if (mt == MT_DATA)
    {
        disp_data_msg(iuwbs, data, len);
    }
    else if (mt == MT_NTF)
    {
        disp_ntf_msg(iuwbs, data, len);
    }
    else // if (mt == MT_RSP)
    {
        disp_resp_msg(iuwbs, data, len);
    }
}

static iter_ops_e process_plat_pkt(mk_list_t *pkt_reg, void *_pkt, va_list vl)
{
    (void) pkt_reg;

    plat_pkt_t *pkt = (plat_pkt_t *)_pkt;
    iuwbs_t *iuwbs = va_arg(vl, iuwbs_t *);

    uint16_t d_cnt = uci_vfy_pkt_hdr_roughly(pkt->data, pkt->len);

    // to make trace output more readable
    UH_TRACE("\r\n");
    UH_TRACE4("uwbs:[%u:%u] drop:[%u] out of:[%u]", iuwbs->uwbs.bid, iuwbs->uwbs.uid, d_cnt, pkt->len);

    if (d_cnt >= pkt->len)
    {
        goto __kick_quit;
    }

    uint8_t const *data = &pkt->data[d_cnt];
    uint16_t len = pkt->len - d_cnt;
    while (len > 0)
    {
        uint16_t pkt_len = uci_vfy_pkt_bdy_roughly(data, len);
        if (pkt_len == 0)
        {
            goto __kick_quit;
        }

        reasm_fsm_e rfsm = reasm_msg_segs(iuwbs, data, pkt_len);
        if (rfsm == RFSM_NO_NEED)
        {
            disp_msg(iuwbs, data, pkt_len);
        }
        else if (rfsm == RFSM_CONTIUNE)
        {
            iuwbs->reasm_timer = uh_get_tick();
        }
        else if (rfsm == RFSM_DONE)
        {
            disp_msg(iuwbs, iuwbs->s_buff, iuwbs->s_offset);

            iuwbs->s_offset = 0;
            iuwbs->s_ekey = 0;
        }

        data += pkt_len;
        len -= pkt_len;
    }

__kick_quit:
    uh_buf_release(iuwbs->uwbs.bid, iuwbs->uwbs.uid, pkt->data);

    uint32_t key = uh_enter_critical();
    {
        mk_list_push_back(&iuwbs->pkt_avail, mk_list_pop_front(&iuwbs->pkt_reg));
    }
    uh_exit_critical(key);

    return UITER_CONTINUE;
}

static int32_t add_pnodes_to_bus(iuwbs_t *iuwbs, uci_msg_pnode_t *pnodes, void *ctx, uint16_t *no_of_pnodes)
{
    int32_t ret = UEC_SUCCESS;

    if (iuwbs->dev_stat >= DEV_STATE_UNKNOWN)
    {
        UH_TRACE4("dev_stat = %x",iuwbs->dev_stat);
        ret = UEC_UWBS_STATE_ERR;
    }
    else if (iuwbs->f.reset)
    {
        ret = UEC_UWBS_STATE_RESET;
    }

    if (ret != UEC_SUCCESS)
    {
        uh_free_detch_pnodes(pnodes);
        return ret;
    }

    uint16_t s_id;
    uint32_t key = uh_enter_critical();
    {
        s_id = iuwbs->s_id++;
    }
    uh_exit_critical(key);

    uint16_t count = 0;
    uci_msg_pnode_t *last = pnodes;
    while (1)
    {
        count++;

        last->iuwbs = (void *)iuwbs;
        last->ctx = ctx;
        last->s_id = s_id;

        if (last->next != NULL)
        {
            last = last->next;
        }
        else
        {
            break;
        }
    }

    uh_bus_add_pnodes(iuwbs, pnodes, last);
    if (no_of_pnodes != NULL)
    {
        *no_of_pnodes = count;
    }

    return UEC_SUCCESS;
}

uwbs_t *uh_uwbs_create(uint32_t bid, uint32_t uid, uwbs_cb_t cb)
{
    UH_ASSERT(cb != NULL, "Invalid parameter");

    iuwbs_t *iuwbs = uh_malloc(sizeof(iuwbs_t));
    UH_TRACE4("uwbs:[%u:%u] malloc iuwbs:[%p] size:[%u]", bid, uid, (void *)iuwbs, sizeof(iuwbs_t));

    if (iuwbs == NULL)
    {
        return NULL;
    }

    memset(iuwbs, 0x00, sizeof(iuwbs_t));

    iuwbs->uwbs.cb = cb;
    iuwbs->uwbs.bid = bid;
    iuwbs->uwbs.uid = uid;
    iuwbs->dev_stat = DEV_STATE_READY;//DEV_STATE_UNKNOWN;

    uh_sess_init(&iuwbs->agg_sess);

    mk_list_init(&iuwbs->pkt_avail);
    mk_list_init(&iuwbs->pkt_reg);
    for (int32_t i = 0; i < ARRAY_SIZE(iuwbs->pkt_buf); i++)
    {
        mk_list_push_back(&iuwbs->pkt_avail, (mk_list_elem_t *)&iuwbs->pkt_buf[i]);
    }

    int32_t ret = uh_bus_add_iuwbs(iuwbs);
    if (ret != UEC_SUCCESS)
    {
        UH_TRACE3("uwbs:[%u:%u] add to bus failed:[0x%x]", bid, uid, ret);
        UH_TRACE3("uwbs:[%u:%u] free iuwbs:[%p]", bid, uid, (void *)iuwbs);
        uh_free(iuwbs);
    }
    else
    {
        return &iuwbs->uwbs;
    }

    return NULL;
}

int32_t uh_uwbs_dev_reset(uwbs_t *uwbs, uint8_t code)
{
    UH_ASSERT(uwbs != NULL, "Invalid parameter");

    iuwbs_t *iuwbs = CONTAINER_OF(uwbs, iuwbs_t, uwbs);
    ABT_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, UEC_UWBS_NOT_FOUND);

    if (iuwbs->f.reset)
    {
        return UEC_UWBS_STATE_RESET;
    }

    uci_msg_pnode_t *pnode = uci_core_dev_reset(code);
    if (pnode == NULL)
    {
        return UEC_OUT_OF_MEMORY;
    }

    iuwbs->f.reset = 1;

    // drop all the pending pnodes since we are going to reset the whole UWBS instance
    uh_bus_free_pnodes_by(iuwbs, PNODE_BY_IUWBS, (void *)iuwbs);

    pnode->iuwbs = (void *)iuwbs;
    pnode->ctx = NULL;

    uint32_t key = uh_enter_critical();
    {
        pnode->s_id = iuwbs->s_id++;
    }
    uh_exit_critical(key);

    uh_bus_add_pnodes(iuwbs, pnode, pnode);

    return UEC_SUCCESS;
}

int32_t uh_uwbs_assign_reasm_buf(uwbs_t *uwbs, uint32_t *s_buff, uint16_t s_depth)
{
    UH_ASSERT(uwbs != NULL, "Invalid parameter");
    UH_ASSERT((s_buff != NULL) && (s_depth > CTRL_PKT_MAX_SIZE), "Invalid parameter");

    if (((uint32_t)s_buff & 0x03) != 0)
    {
        return UEC_ADDR_NON_ALIGNED;
    }

    iuwbs_t *iuwbs = CONTAINER_OF(uwbs, iuwbs_t, uwbs);
    ABT_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, UEC_UWBS_NOT_FOUND);

    uint32_t key = uh_enter_critical();
    {
        if (iuwbs->s_buff != NULL)
        {
            uh_exit_critical(key);
            return UEC_SEGT_BUFF_NOT_NULL;
        }

        iuwbs->s_buff = (uint8_t *)s_buff;
        iuwbs->s_depth = s_depth;
    }
    uh_exit_critical(key);

    return UEC_SUCCESS;
}

int32_t uh_uwbs_add_non_sess_pnodes(uwbs_t *uwbs, uci_msg_pnode_t *pnodes, void *ctx)
{
    UH_ASSERT((uwbs != NULL) && (pnodes != NULL), "Invalid parameter");

    iuwbs_t *iuwbs = CONTAINER_OF(uwbs, iuwbs_t, uwbs);
    ABT_AND_CLEAN_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, uh_free_detch_pnodes(pnodes), UEC_UWBS_NOT_FOUND);

    return add_pnodes_to_bus(iuwbs, pnodes, ctx, NULL);
}

int32_t uh_uwbs_sess_init(uwbs_t *uwbs, uint32_t id, sess_cb_t cb, uci_msg_pnode_t *pnodes)
{
    UH_ASSERT((uwbs != NULL) && (cb != NULL) && (pnodes != NULL), "Invalid parameter");

    iuwbs_t *iuwbs = CONTAINER_OF(uwbs, iuwbs_t, uwbs);
    ABT_AND_CLEAN_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, uh_free_detch_pnodes(pnodes), UEC_UWBS_NOT_FOUND);

    return uh_sess_init_cfg_sess(&iuwbs->agg_sess, id, cb, pnodes);
}

int32_t uh_uwbs_add_sess_pnodes(uwbs_t *uwbs, uint32_t handle, uci_msg_pnode_t *pnodes)
{
    UH_ASSERT((uwbs != NULL) && (pnodes != NULL), "Invalid parameter");

    iuwbs_t *iuwbs = CONTAINER_OF(uwbs, iuwbs_t, uwbs);
    ABT_AND_CLEAN_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, uh_free_detch_pnodes(pnodes), UEC_UWBS_NOT_FOUND);

    return uh_sess_add_sess_pnodes(&iuwbs->agg_sess, handle, pnodes);
}

int32_t uh_uwbs_sess_crt_ll(uwbs_t *uwbs, uint32_t handle, uci_msg_pnode_t *pnodes)
{
    UH_ASSERT(uwbs != NULL, "Invalid parameter");

    iuwbs_t *iuwbs = CONTAINER_OF(uwbs, iuwbs_t, uwbs);
    ABT_AND_CLEAN_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, uh_free_detch_pnodes(pnodes), UEC_UWBS_NOT_FOUND);

    return uh_sess_crt_cfg_ll(&iuwbs->agg_sess, handle, pnodes);
}

int32_t uh_uwbs_add_ll_pnodes(uwbs_t *uwbs, uint32_t conn_id, uci_msg_pnode_t *pnodes)
{
    UH_ASSERT((uwbs != NULL) && (pnodes != NULL), "Invalid parameter");

    iuwbs_t *iuwbs = CONTAINER_OF(uwbs, iuwbs_t, uwbs);
    ABT_AND_CLEAN_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, uh_free_detch_pnodes(pnodes), UEC_UWBS_NOT_FOUND);

    return uh_sess_add_ll_pnodes(&iuwbs->agg_sess, conn_id, pnodes);
}

int32_t uh_uwbs_send_byp_data_pkt(uwbs_t *uwbs, uint32_t handle, uint8_t dest[8], uint8_t const *data, uint16_t bytes)
{
    UH_ASSERT((uwbs != NULL) && (dest != NULL) && (data != NULL) && (bytes > 0), "Invalid parameter");

    iuwbs_t *iuwbs = CONTAINER_OF(uwbs, iuwbs_t, uwbs);
    ABT_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, UEC_UWBS_NOT_FOUND);

    if (bytes > iuwbs->max_dsize)
    {
        return UEC_PARAM_INVALID;
    }

    return uh_sess_send_byp_data_pkt(&iuwbs->agg_sess, handle, dest, data, bytes);
}

int32_t uh_uwbs_send_ll_data_pkt(uwbs_t *uwbs, uint32_t conn_id, uint8_t const *data, uint16_t bytes)
{
    UH_ASSERT((uwbs != NULL) && (data != NULL) && (bytes > 0), "Invalid parameter");

    iuwbs_t *iuwbs = CONTAINER_OF(uwbs, iuwbs_t, uwbs);
    ABT_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, UEC_UWBS_NOT_FOUND);

    if (bytes > iuwbs->max_dsize)
    {
        return UEC_PARAM_INVALID;
    }

    return uh_sess_send_ll_data_pkt(&iuwbs->agg_sess, conn_id, data, bytes);
}

int32_t uh_uwbs_sess_id_to_handles(uwbs_t *uwbs, uint32_t id, uint32_t *handles)
{
    UH_ASSERT(uwbs != NULL, "Invalid parameter");

    iuwbs_t *iuwbs = CONTAINER_OF(uwbs, iuwbs_t, uwbs);
    ABT_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, -1);

    return uh_sess_find_handles_by_id(&iuwbs->agg_sess, id, handles);
}

int32_t uh_uwbs_sess_handle_to_id(uwbs_t *uwbs, uint32_t handle, uint32_t *id)
{
    UH_ASSERT(uwbs != NULL, "Invalid parameter");

    iuwbs_t *iuwbs = CONTAINER_OF(uwbs, iuwbs_t, uwbs);
    ABT_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, -1);

    return uh_sess_find_id_by_handle(&iuwbs->agg_sess, handle, id);
}

uci_dev_state_e uh_uwbs_get_state(uwbs_t *uwbs)
{
    UH_ASSERT(uwbs != NULL, "Invalid parameter");

    iuwbs_t *iuwbs = CONTAINER_OF(uwbs, iuwbs_t, uwbs);
    ABT_IF_IUWBS_NOT_FOUND(uwbs, iuwbs, DEV_STATE_UNKNOWN);

    return iuwbs->dev_stat;
}

int32_t uh_uwbs_add_pnodes(iuwbs_t *iuwbs, uci_msg_pnode_t *pnodes, void *ctx, uint16_t *no_of_segs)
{
    return add_pnodes_to_bus(iuwbs, pnodes, ctx, no_of_segs);
}

pkt_act_e uh_uwbs_next_move(iuwbs_t *iuwbs)
{
    if (iuwbs->f.acked)
    {
        iuwbs->f.acked = 0;
        return UA_SEND_NEXT;
    }
    else if (iuwbs->f.retry)
    {
        iuwbs->f.retry = 0;
        return UA_RETRY_CURRENT;
    }

    return UA_DO_NOTHING;
}

int32_t uh_uwbs_tko_plat_pkt(iuwbs_t *iuwbs, uint8_t const *data, uint16_t len)
{
    uint32_t key = uh_enter_critical();
    {
        plat_pkt_t *slot = (plat_pkt_t *)mk_list_pop_front(&iuwbs->pkt_avail);
        if (slot == NULL)
        {
            uh_exit_critical(key);

            UH_TRACE2("uwbs:[%u:%u] has no more room to record the data, drop", iuwbs->uwbs.bid, iuwbs->uwbs.uid);
            return UEC_INTL_SLOTS_OVERFLOW;
        }

        slot->data = data;
        slot->len = len;

        mk_list_push_back(&iuwbs->pkt_reg, (mk_list_elem_t *)slot);
    }
    uh_exit_critical(key);

    uh_req_to_sche();

    return UEC_SUCCESS;
}

void uh_uwbs_send_started(iuwbs_t *iuwbs, uci_msg_pnode_t *pnode, uci_msg_cnode_t *cnode)
{
    UH_ASSERT(iuwbs->pnode == NULL, "pnode:[%p] must be NULL", iuwbs->pnode);

    iuwbs->pnode = pnode;

    iuwbs->e_mt = PKT_MT(cnode->dump[0]);
    if (iuwbs->e_mt == MT_DATA)
    {
        iuwbs->e_key = DATA_PKT_DPF(cnode->dump[0]);
    }
    else
    {
        iuwbs->e_key = CTRL_PKT_CMD_2_KEY(cnode->dump[0], cnode->dump[1]);
    }

    // just incase the bus couldn't send any data
    iuwbs->resp_timer = uh_get_tick();
}

void uh_uwbs_send_cmplt(iuwbs_t *iuwbs, uci_msg_pnode_t *pnode)
{
    UH_ASSERT(iuwbs->pnode == pnode, "iuwbs->pnode:[%p] must be the same with pnode:[%p]", iuwbs->pnode, pnode);

    // restore the resp_timer
    iuwbs->resp_timer = uh_get_tick();
}

__attribute__((weak)) void uh_tko_reasm_evt(uwbs_t *uwbs, uh_reasm_stat_t *stat)
{
    (void) uwbs;

    UH_ASSERT(0, "you must override this function to takeover reassemble events:[0x%x]", stat->status);
    while (1);
}

uint32_t uh_kick_uwbs(iuwbs_t *iuwbs)
{
    uh_list_iter(&iuwbs->pkt_reg, process_plat_pkt, iuwbs);
    uh_kick_sess(&iuwbs->agg_sess);

    uint32_t diff;
    uint32_t now = uh_get_tick();

    uint32_t reasm_ttw = UINT32_MAX;
    if (iuwbs->s_offset > 0)
    {
        diff = uh_calc_diff(now, iuwbs->reasm_timer);
        if (diff < UH_REASM_GUARD_TIMEOUT)
        {
            reasm_ttw = UH_REASM_GUARD_TIMEOUT - diff;
        }
        else
        {
            UH_TRACE3("uwbs:[%u:%u] key:[0x%x] reasm timeout", iuwbs->uwbs.bid, iuwbs->uwbs.uid, iuwbs->s_ekey);
            reasm_abort_and_inform(iuwbs, UEC_REASM_TIMEOUT, iuwbs->s_ekey);
        }
    }

    uint32_t ack_ttw = UINT32_MAX;
    if (iuwbs->pnode != NULL)
    {
        diff = uh_calc_diff(now, iuwbs->resp_timer);
        if (diff < UH_RESP_GUARD_TIMEOUT)
        {
            ack_ttw = UH_RESP_GUARD_TIMEOUT - diff;
        }
        else
        {
            disp_ack_timeout_evt(iuwbs);
        }
    }

    uint32_t reset_ttw = UINT32_MAX;
    if (iuwbs->f.reset == 2)
    {
        diff = uh_calc_diff(now, iuwbs->reset_timer);
        if (diff < UH_UWBS_RESET_TIMEOUT)
        {
            reset_ttw = UH_UWBS_RESET_TIMEOUT - diff;
        }
        else
        {
            iuwbs->e_key = UCI_CORE_DEVICE_STATE_NTF;
            disp_ack_timeout_evt(iuwbs);
        }
    }

    uint32_t next_ttw = (ack_ttw < reasm_ttw) ? ack_ttw : reasm_ttw;
    return (next_ttw < reset_ttw) ? next_ttw : reset_ttw;
}
