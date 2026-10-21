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

#include "uh_internal.h"
#include "uh_sess.h"

/**
 * @brief   Session slot
 */
typedef struct {
    void                *next;      /*!< Points to the next block of session records */
    sess_cb_t           cb;         /*!< A session callback from upper layer */
    uci_msg_pnode_t     *pnodes;    /*!< A detached pnode which contains commands to init and cfg a session */
    uint32_t            id;         /*!< Session ID */
    uint32_t            handle;     /*!< Session handle */
    uci_sess_state_e    state;      /*!< @ref uci_sess_state_e */
} sess_t;

/**
 * @brief   Logical Link slot
 */
typedef struct {
    void        *next;          /*!< Points to the next block of logical link records */
    sess_t      *sess;          /*!< Points to session that this logical link belongs to */
    uint32_t    conn_id;        /*!< Connection Identifier */
    uint16_t    seq_num;        /*!< Data sequence number */
    uint16_t    no_of_segs;     /*!< Number of segmentations left to send */
    uint16_t    s_id;           /*!< submit id of group of pnodes */

    struct {
        uint8_t credit:1;      /*!< Credit availability */
        uint8_t sending:1;     /*!< Sending condition */
        uint8_t suspend:1;     /*!< Suspend condition */
    } f;
} ll_t;

static iter_ops_e cmp_sess_handle(mk_list_t *ss, void *_sess, va_list vl)
{
    (void) ss;

    uint32_t handle = (uint32_t)va_arg(vl, size_t);
    return (((sess_t *)_sess)->handle == handle) ? UITER_STOP : UITER_CONTINUE;
}

static sess_t *get_sess(agg_sess_t *agg_sess, uint32_t handle)
{
    return uh_list_iter(&agg_sess->ss, cmp_sess_handle, handle);
}

static iter_ops_e cmp_ll_conn_id(mk_list_t *lls, void *_ll, va_list vl)
{
    (void) lls;

    uint32_t conn_id = (uint32_t)va_arg(vl, size_t);
    return (((ll_t *)_ll)->conn_id == conn_id) ? UITER_STOP : UITER_CONTINUE;
}

static ll_t *get_ll(agg_sess_t *agg_sess, uint32_t conn_id)
{
    return uh_list_iter(&agg_sess->lls, cmp_ll_conn_id, conn_id);
}

static void free_ll(agg_sess_t *agg_sess, ll_t *ll)
{
    uint32_t key = uh_enter_critical();
    {
        mk_list_extract(&agg_sess->lls, (mk_list_elem_t *)ll);
    }
    uh_exit_critical(key);

    // incase there are left data messages and commands
    uh_bus_free_pnodes_by(CONTAINER_OF(agg_sess, iuwbs_t, agg_sess), PNODE_BY_CTX, (void *)ll);

    UH_TRACE2("ll:[%p] conn_id:[0x%x]", (void *)ll, ll->conn_id);
    uh_free(ll);
}

static iter_ops_e free_ll_by_sess(mk_list_t *lls, void *_ll, va_list vl)
{
    (void) lls;

    ll_t *ll = (ll_t *)_ll;
    agg_sess_t *agg_sess = va_arg(vl, agg_sess_t *);
    sess_t *sess = va_arg(vl, sess_t *);

    if (ll->sess == sess)
    {
        uint32_t conn_id = ll->conn_id;

        free_ll(agg_sess, ll);

        // this is a fake @ref UH_SESS_LL_UWBS_CLS_NTF
        // and use to inform the upper layer we have to reclaim this logical link
        uci_uwbs_ntf_t ntf;
        uci_sess_ll_uwbs_cls_ntf_t *ll_uwbs_cls = &ntf.ll_uwbs_cls;
        ll_uwbs_cls->conn_id = conn_id;
        ll_uwbs_cls->status = LOGICAL_UWBS_UNKNOWN_REASON;

        uh_cb_evt_t evt = {
            .status = STATUS_OK,
            .type = UH_CB_EVT_NTF,
            .whoami = UH_SESS_LL_UWBS_CLS_NTF,
            .u.ntf = &ntf,
        };

        iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
        sess->cb(&iuwbs->uwbs, sess->id, conn_id, &evt);
    }

    return UITER_CONTINUE;
}

static void free_sess(agg_sess_t *agg_sess, sess_t *sess)
{
    uint32_t key = uh_enter_critical();
    {
        mk_list_extract(&agg_sess->ss, (mk_list_elem_t *)sess);
    }
    uh_exit_critical(key);

    uh_list_iter(&agg_sess->lls, free_ll_by_sess, agg_sess, sess);

    uh_free_detch_pnodes(sess->pnodes);
    uh_bus_free_pnodes_by(CONTAINER_OF(agg_sess, iuwbs_t, agg_sess), PNODE_BY_CTX, (void *)sess);

    UH_TRACE3("sess:[%p] id:[0x%x] handle:[0x%x]", (void *)sess, sess->id, sess->handle);
    uh_free(sess);
}

static iter_ops_e evict_sess(mk_list_t *ss, void *_sess, va_list vl)
{
    (void) ss;

    sess_t *sess = (sess_t *)_sess;
    agg_sess_t *agg_sess = va_arg(vl, agg_sess_t *);
    sess_cb_t cb = sess->cb;
    uint32_t id = sess->id;
    uint32_t handle = sess->handle;

    free_sess(agg_sess, sess);

    // this is a fake @ref UCI_SESSION_STATUS_NTF
    // and use to inform the upper layer we have to reclaim this session
    uci_uwbs_ntf_t ntf;
    uci_sess_stat_ntf_t *sess_stat = &ntf.sess_stat;
    sess_stat->handle = handle;
    sess_stat->state = SESSION_STATE_DEINIT;
    sess_stat->code = ERROR_UWBS_FAILURE;

    uh_cb_evt_t evt = {
        .status = STATUS_OK,
        .type = UH_CB_EVT_NTF,
        .whoami = UCI_SESSION_STATUS_NTF,
        .u.ntf = &ntf,
    };

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    cb(&iuwbs->uwbs, id, handle, &evt);

    return UITER_CONTINUE;
}

static iter_ops_e evict_hng_ll(mk_list_t *hng_lls, void *_ll, va_list vl)
{
    (void) hng_lls;
    (void) vl;

    UH_TRACE1("ll:[%p]", (void *)_ll);
    uh_free(_ll);

    return UITER_CONTINUE;
}

static bool sess_init_handle(agg_sess_t *agg_sess, void *ctx, uh_cb_evt_t *evt)
{
    sess_t *sess = (sess_t *)ctx;

    sess_cb_t cb = sess->cb;
    uint32_t id = sess->id;
    uint32_t handle;

    if (evt->status == STATUS_OK)
    {
        const uci_sess_init_t *sess_init = &evt->u.resp->sess_init;

        sess->handle = sess_init->handle;
        handle = sess->handle;

        UH_TRACE2("session:[0x%x] was assigned to handle:[0x%x]", sess->id, sess->handle);

        // This module firmware returns the session handle inside SESSION_INIT_RSP
        // and does NOT emit a separate SESSION_STATUS_NTF(state=INIT). The queued
        // session commands (e.g. SET_APP_CONFIG chained by uh_sess_init) would
        // otherwise wait forever for that notification in sess_stat_ntf_handle().
        // Now that the handle is known, flush them here. Idempotent: if the INIT
        // notification does arrive later, sess->pnodes is already empty.
        sess->state = SESSION_STATE_INIT;
        while (sess->pnodes != NULL)
        {
            uci_msg_pnode_t *pnode = sess->pnodes;
            sess->pnodes = pnode->next;

            // override session handle with the correct value
            uci_msg_cnode_t *cnode = (uci_msg_cnode_t *)mk_list_pick(&pnode->cnodes);
            uint32_encode_le(sess->handle, (uint8_t *)&cnode->dump[PKT_HDR_LEN]);

            pnode->next = NULL;
            uh_uwbs_add_pnodes(CONTAINER_OF(agg_sess, iuwbs_t, agg_sess), pnode, (void *)sess, NULL);
        }
    }
    else
    {
        handle = 0;
        free_sess(agg_sess, sess);
    }

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    cb(&iuwbs->uwbs, id, handle, evt);

    return true;
}

static bool sess_deinit_handle(agg_sess_t *agg_sess, void *ctx, uh_cb_evt_t *evt)
{
    sess_t *sess = (sess_t *)ctx;

    sess->state = SESSION_STATE_DEINIT;

    sess_cb_t cb = sess->cb;
    uint32_t id = sess->id;
    uint32_t handle = sess->handle;

    if (evt->status == STATUS_OK)
    {
        uh_bus_free_pnodes_by(CONTAINER_OF(agg_sess, iuwbs_t, agg_sess), PNODE_BY_CTX, (void *)sess);
        // MK8000 firmware does not send SESSION_STATUS_NTF(state=DEINIT) after
        // the DEINIT response, so free_sess() in sess_stat_ntf_handle() never
        // runs. Release the session here to avoid leaking sess_t and pnodes.
        // If a late STATUS_NTF does arrive, get_sess() returns NULL and the
        // notification is harmlessly ignored.
        free_sess(agg_sess, sess);
    }

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    cb(&iuwbs->uwbs, id, handle, evt);

    return true;
}

static bool ll_crt_handle(agg_sess_t *agg_sess, void *ctx, uh_cb_evt_t *evt)
{
    ll_t *ll = (ll_t *)ctx;
    sess_t *sess = (sess_t *)ll->sess;
    uint32_t conn_id;

    if (evt->status == STATUS_OK)
    {
        const uci_sess_crt_ll_t *crt_ll = &evt->u.resp->crt_ll;

        ll->conn_id = crt_ll->conn_id;
        conn_id = ll->conn_id;
    }
    else
    {
        conn_id = 0;
        free_ll(agg_sess, ll);
    }

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    sess->cb(&iuwbs->uwbs, sess->id, conn_id, evt);

    return true;
}

static bool ll_cls_handle(agg_sess_t *agg_sess, void *ctx, uh_cb_evt_t *evt)
{
    (void) agg_sess;

    ll_t *ll = (ll_t *)ctx;
    sess_t *sess = (sess_t *)ll->sess;

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    sess->cb(&iuwbs->uwbs, sess->id, ll->conn_id, evt);

    return true;
}

static bool ll_get_param_handle(agg_sess_t *agg_sess, void *ctx, uh_cb_evt_t *evt)
{
    (void) agg_sess;

    ll_t *ll = (ll_t *)ctx;
    sess_t *sess = (sess_t *)ll->sess;

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    sess->cb(&iuwbs->uwbs, sess->id, ll->conn_id, evt);

    return true;
}

static bool sess_comm_resp_handle(agg_sess_t *agg_sess, void *ctx, uh_cb_evt_t *evt)
{
    (void) agg_sess;

    sess_t *sess = (sess_t *)ctx;

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    sess->cb(&iuwbs->uwbs, sess->id, sess->handle, evt);

    return true;
}

static bool sess_stat_ntf_handle(agg_sess_t *agg_sess, uh_cb_evt_t *evt)
{
    const uci_sess_stat_ntf_t *sess_stat = &evt->u.ntf->sess_stat;

    sess_t *sess = get_sess(agg_sess, sess_stat->handle);
    if (sess == NULL)
    {
        return false;
    }

    sess_cb_t cb = sess->cb;
    uint32_t id = sess->id;
    uint32_t handle = sess->handle;

    sess->state = sess_stat->state;
    if (sess_stat->state == SESSION_STATE_DEINIT)
    {
        free_sess(agg_sess, sess);
    }
    else if (sess_stat->state == SESSION_STATE_INIT)
    {
        // in @ref SESSION_STATE_INIT, it's safe to send all the session related commands
        while (sess->pnodes != NULL)
        {
            uci_msg_pnode_t *pnode = sess->pnodes;
            sess->pnodes = pnode->next;

            // override session handle with the correct value
            uci_msg_cnode_t *cnode = (uci_msg_cnode_t *)mk_list_pick(&pnode->cnodes);
            uint32_encode_le(sess->handle, (uint8_t *)&cnode->dump[PKT_HDR_LEN]);

            pnode->next = NULL;
            uh_uwbs_add_pnodes(CONTAINER_OF(agg_sess, iuwbs_t, agg_sess), pnode, (void *)sess, NULL);
        }
    }

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    cb(&iuwbs->uwbs, id, handle, evt);

    return true;
}

static bool ll_crt_ntf_handle(agg_sess_t *agg_sess, uh_cb_evt_t *evt)
{
    const uci_sess_crt_ll_ntf_t *crt_ll = &evt->u.ntf->crt_ll;

    ll_t *ll = get_ll(agg_sess, crt_ll->conn_id);
    if (ll == NULL)
    {
        return false;
    }

    sess_t *sess = (sess_t *)ll->sess;
    uint32_t conn_id = ll->conn_id;

    if (crt_ll->status == LOGICAL_LINK_ERROR)
    {
        free_ll(agg_sess, ll);
    }

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    sess->cb(&iuwbs->uwbs, sess->id, conn_id, evt);

    return true;
}

static bool ll_uwbs_crt_ntf_handle(agg_sess_t *agg_sess, uh_cb_evt_t *evt)
{
    const uci_sess_ll_uwbs_crt_ntf_t *ll_uwbs_crt = &evt->u.ntf->ll_uwbs_crt;

    sess_t *sess = get_sess(agg_sess, ll_uwbs_crt->handle);
    if (sess == NULL)
    {
        return false;
    }

    ll_t *ll = uh_malloc(sizeof(ll_t));
    UH_TRACE2("malloc ll:[%p] size:[%u]", (void *)ll, sizeof(ll_t));
    if (ll != NULL)
    {
        ll->sess = sess;
        ll->conn_id = ll_uwbs_crt->conn_id;
        ll->seq_num = 0;
        ll->f.credit = 1;
        ll->f.sending = 0;
        ll->f.suspend = 0;

        uint32_t key = uh_enter_critical();
        {
            mk_list_push_back(&agg_sess->lls, (mk_list_elem_t *)ll);
        }
        uh_exit_critical(key);
    }
    else
    {
        evt->status = STATUS_OUT_OF_MEMORY;
    }

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    sess->cb(&iuwbs->uwbs, sess->id, ll_uwbs_crt->conn_id, evt);

    return true;
}

static bool ll_uwbs_cls_ntf_handle(agg_sess_t *agg_sess, uh_cb_evt_t *evt)
{
    const uci_sess_ll_uwbs_cls_ntf_t *ll_uwbs_cls = &evt->u.ntf->ll_uwbs_cls;

    ll_t *ll = get_ll(agg_sess, ll_uwbs_cls->conn_id);
    if (ll == NULL)
    {
        return false;
    }

    sess_t *sess = (sess_t *)ll->sess;
    uint32_t conn_id = ll->conn_id;

    if (uh_is_sending_pnode(CONTAINER_OF(agg_sess, iuwbs_t, agg_sess), PNODE_BY_CTX, (void *)ll))
    {
        // it's not safe to reclaim this ll while the bus is sending it's message
        // we will free this ll in the next time we handle response event
        uint32_t key = uh_enter_critical();
        {
            mk_list_extract(&agg_sess->lls, (mk_list_elem_t *)ll);
        }
        uh_exit_critical(key);

        // we should drop all pnodes releate to this ll to avoid causing any error and exceptions
        // since this ll is closed by remote UWBS instance
        uh_bus_free_pnodes_by(CONTAINER_OF(agg_sess, iuwbs_t, agg_sess), PNODE_BY_CTX, (void *)ll);

        mk_list_push_back(&agg_sess->hng_lls, (mk_list_elem_t *)ll);
    }
    else
    {
        free_ll(agg_sess, ll);
    }

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    sess->cb(&iuwbs->uwbs, sess->id, conn_id, evt);

    return true;
}

static bool data_xfer_stat_ntf_handle(agg_sess_t *agg_sess, uh_cb_evt_t *evt)
{
    const uci_sess_dxfer_stat_ntf_t *dxfer_stat = &evt->u.ntf->dxfer_stat;

    ll_t *ll = get_ll(agg_sess, dxfer_stat->conn_id);
    if (ll == NULL)
    {
        return false;
    }

    if (evt->status == STATUS_OK)
    {
        // something happend and the session can not accept any data message any more
        if (dxfer_stat->status == DXFER_STATUS_ERROR_RANGING_ROUND_IS_SUSPENDED)
        {
            ll->f.suspend = 1;
        }

        // something went wrong, we should drop all the left segmentations if exist
        if (ll->no_of_segs > 0)
        {
            uh_bus_free_pnodes_by(CONTAINER_OF(agg_sess, iuwbs_t, agg_sess), PNODE_BY_SID, (void *)&ll->s_id);
        }

        ll->f.sending = 0;
    }

    sess_t *sess = (sess_t *)ll->sess;
    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    sess->cb(&iuwbs->uwbs, sess->id, ll->conn_id, evt);

    return true;
}

static bool comm_ntf_handle(agg_sess_t *agg_sess, uh_cb_evt_t *evt)
{
    uint32_t handle = *((uint32_t *)evt->u.ntf);

    const sess_t *sess = get_sess(agg_sess, handle);
    if (sess != NULL)
    {
        iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
        sess->cb(&iuwbs->uwbs, sess->id, sess->handle, evt);
    }

    return (sess != NULL);
}

static bool data_credit_ntf_handle(agg_sess_t *agg_sess, void *ctx, uh_cb_evt_t *evt)
{
    ll_t *ll = (ll_t *)ctx;
    sess_t *sess = (sess_t *)ll->sess;

    if (evt->status == STATUS_OK)
    {
        const uci_sess_dcredit_ntf_t *data_credit = &evt->u.ntf->data_credit;

        ll->no_of_segs--;
        ll->f.credit = data_credit->avail;
        ll->f.suspend = (ll->f.credit == 0);
    }

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    sess->cb(&iuwbs->uwbs, sess->id, ll->conn_id, evt);

    return true;
}

void uh_sess_init(agg_sess_t *agg_sess)
{
    mk_list_init(&agg_sess->ss);
    mk_list_init(&agg_sess->lls);
    mk_list_init(&agg_sess->hng_lls);
}

int32_t uh_sess_init_cfg_sess(agg_sess_t *agg_sess, uint32_t id, sess_cb_t cb, uci_msg_pnode_t *pnodes)
{
    sess_t *sess = uh_malloc(sizeof(sess_t));
    UH_TRACE2("malloc sess:[%p] size:[%u]", (void *)sess, sizeof(sess_t));
    if (sess == NULL)
    {
        uh_free_detch_pnodes(pnodes);
        return UEC_OUT_OF_MEMORY;
    }

    uci_msg_pnode_t *pnode = pnodes;

    sess->cb = cb;
    sess->id = id;
    sess->handle = 0;
    sess->pnodes = pnode->next;
    sess->state = SESSION_STATE_PEND;
    pnode->next = NULL;

    int32_t ret = uh_uwbs_add_pnodes(CONTAINER_OF(agg_sess, iuwbs_t, agg_sess), pnode, (void *)sess, NULL);
    if (ret == UEC_SUCCESS)
    {
        uint32_t key = uh_enter_critical();
        {
            mk_list_push_back(&agg_sess->ss, (mk_list_elem_t *)sess);
        }
        uh_exit_critical(key);
    }
    else
    {
        uh_free_detch_pnodes(sess->pnodes);

        UH_TRACE3("free sess:[%p] id:[0x%x] handle:[0x%x]", (void *)sess, sess->id, sess->handle);
        uh_free(sess);
    }

    return ret;
}

int32_t uh_sess_add_sess_pnodes(agg_sess_t *agg_sess, uint32_t handle, uci_msg_pnode_t *pnodes)
{
    sess_t *sess = get_sess(agg_sess, handle);
    if (sess == NULL)
    {
        return UEC_SESS_NOT_FOUND;
    }
    else if (sess->state == SESSION_STATE_DEINIT)
    {
        return UEC_SESS_STATE_ERR;
    }

    return uh_uwbs_add_pnodes(CONTAINER_OF(agg_sess, iuwbs_t, agg_sess), pnodes, sess, NULL);
}

int32_t uh_sess_crt_cfg_ll(agg_sess_t *agg_sess, uint32_t handle, uci_msg_pnode_t *pnodes)
{
    int32_t ret;

    sess_t * sess = get_sess(agg_sess, handle);
    if (sess == NULL)
    {
        ret = UEC_SESS_NOT_FOUND;
        goto __ll_crt_failed;
    }

    if ((sess->state != SESSION_STATE_IDLE) && (sess->state != SESSION_STATE_ACTIVE))
    {
        ret = UEC_SESS_STATE_ERR;
        goto __ll_crt_failed;
    }

    ll_t *ll = uh_malloc(sizeof(ll_t));
    UH_TRACE2("malloc ll:[%p] size:[%u]", (void *)ll, sizeof(ll_t));
    if (ll == NULL)
    {
        ret = UEC_OUT_OF_MEMORY;
        goto __ll_crt_failed;
    }

    ll->sess = sess;
    ll->conn_id = 0xFFFFFFFF;
    ll->seq_num = 0;
    ll->f.credit = 1;
    ll->f.sending = 0;
    ll->f.suspend = 0;

    ret = uh_uwbs_add_pnodes(CONTAINER_OF(agg_sess, iuwbs_t, agg_sess), (void *)ll, pnodes, NULL);
    if (ret == UEC_SUCCESS)
    {
        uint32_t key = uh_enter_critical();
        {
            mk_list_push_back(&agg_sess->lls, (mk_list_elem_t *)ll);
        }
        uh_exit_critical(key);
    }
    else
    {
        UH_TRACE2("free ll:[%p] conn_id:[0x%x]", (void *)ll, ll->conn_id);
        uh_free(ll);
    }
    return ret;

__ll_crt_failed:
    uh_free_detch_pnodes(pnodes);

    return ret;
}

int32_t uh_sess_add_ll_pnodes(agg_sess_t *agg_sess, uint32_t conn_id, uci_msg_pnode_t *pnodes)
{
    ll_t *ll = get_ll(agg_sess, conn_id);
    if (ll == NULL)
    {
        return UEC_LL_NOT_FOUND;
    }
    else if (ll->sess->state == SESSION_STATE_DEINIT)
    {
        return UEC_SESS_STATE_ERR;
    }

    return uh_uwbs_add_pnodes(CONTAINER_OF(agg_sess, iuwbs_t, agg_sess), pnodes, ll, NULL);
}

int32_t uh_sess_send_byp_data_pkt(agg_sess_t *agg_sess, uint32_t handle, uint8_t dest[8], uint8_t const *data, uint16_t bytes)
{
    ll_t *ll = get_ll(agg_sess, handle);
    if (ll == NULL)
    {
        return UEC_LL_NOT_FOUND;
    }
    else if (ll->sess->state != SESSION_STATE_ACTIVE)
    {
        return UEC_SESS_STATE_ERR;
    }
    else if (ll->f.sending || ll->f.suspend)
    {
        return UEC_LL_NOT_ALLOW_TO_SEND;
    }

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    uci_msg_pnode_t *dmsg_pnodes = uci_pack_byp_data_pkt(handle, dest, ll->seq_num, iuwbs->max_dpkt_pld, data, bytes);
    if (dmsg_pnodes == NULL)
    {
        return UEC_OUT_OF_MEMORY;
    }

    uint16_t no_of_segs;
    int32_t ret = uh_uwbs_add_pnodes(iuwbs, dmsg_pnodes, ll, &no_of_segs);
    if (ret == UEC_SUCCESS)
    {
        ll->no_of_segs = no_of_segs;
        ll->s_id = dmsg_pnodes->s_id;
        ll->seq_num++;
        ll->f.sending = 1;
    }

    return ret;
}

int32_t uh_sess_send_ll_data_pkt(agg_sess_t *agg_sess, uint32_t conn_id, uint8_t const *data, uint16_t bytes)
{
    ll_t *ll = get_ll(agg_sess, conn_id);
    if (ll == NULL)
    {
        return UEC_LL_NOT_FOUND;
    }
    else if (ll->sess->state != SESSION_STATE_ACTIVE)
    {
        return UEC_SESS_STATE_ERR;
    }
    else if (ll->f.sending || ll->f.suspend)
    {
        return UEC_LL_NOT_ALLOW_TO_SEND;
    }

    iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
    uci_msg_pnode_t *dmsg_pnodes = uci_pack_ll_data_pkt(conn_id, ll->seq_num, iuwbs->max_dpkt_pld, data, bytes);
    if (dmsg_pnodes == NULL)
    {
        return UEC_OUT_OF_MEMORY;
    }

    uint16_t no_of_segs;
    int32_t ret = uh_uwbs_add_pnodes(iuwbs, dmsg_pnodes, ll, &no_of_segs);
    if (ret == UEC_SUCCESS)
    {
        ll->no_of_segs = no_of_segs;
        ll->s_id = dmsg_pnodes->s_id;
        ll->seq_num++;
        ll->f.sending = 1;
    }

    return ret;
}

int32_t uh_sess_find_handles_by_id(agg_sess_t *agg_sess, uint32_t id, uint32_t *handles)
{
    uint32_t count = 0;

    mk_list_elem_t *elem;
    MK_LIST_FOR_EACH(&agg_sess->ss, elem)
    {
        sess_t *sess = (sess_t *)elem;
        if (sess->id == id)
        {
            handles[count] = sess->handle;
            count++;
        }
    }

    return count;
}

int32_t uh_sess_find_id_by_handle(agg_sess_t *agg_sess, uint32_t handle, uint32_t *id)
{
    mk_list_elem_t *elem;
    MK_LIST_FOR_EACH(&agg_sess->ss, elem)
    {
        sess_t *sess = (sess_t *)elem;
        if (sess->handle == handle)
        {
            *id = sess->id;
            return 1;
        }
    }

    return 0;
}

void uh_sess_evict_all(agg_sess_t *agg_sess)
{
    uh_list_iter(&agg_sess->hng_lls, evict_hng_ll);
    uh_list_iter(&agg_sess->ss, evict_sess, agg_sess);
}

bool uh_sess_broker_dmsg_ntf(agg_sess_t *agg_sess, uh_cb_evt_t *evt)
{
    uci_uwbs_dmsg_t *dmsg = (uci_uwbs_dmsg_t *)evt->u.dmsg;

    uint32_t xid;
    if (evt->whoami == DATA_MESSAGE_RCV)
    {
        evt->whoami = UH_SESS_BYP_DATA_NTF;
        xid = dmsg->byp_dmsg.handle;
    }
    else
    {
        evt->whoami = UH_SESS_LL_DATA_NTF;
        xid = dmsg->ll_dmsg.conn_id;
    }

    ll_t *ll = get_ll(agg_sess, xid);
    if (ll != NULL)
    {
        sess_t *sess = (sess_t *)ll->sess;
        iuwbs_t *iuwbs = CONTAINER_OF(agg_sess, iuwbs_t, agg_sess);
        sess->cb(&iuwbs->uwbs, sess->id, sess->handle, evt);

        return true;
    }

    return false;
}

bool uh_sess_broker_resp(agg_sess_t *agg_sess, void *ctx, uh_cb_evt_t *evt)
{
    if (evt->whoami == UCI_SESSION_INIT_RSP)
    {
        sess_init_handle(agg_sess, ctx, evt);
    }
    else if (evt->whoami == UCI_SESSION_DEINIT_RSP)
    {
        sess_deinit_handle(agg_sess, ctx, evt);
    }
    else if (evt->whoami == UCI_LOGICAL_LINK_CREATE_RSP)
    {
        ll_crt_handle(agg_sess, ctx, evt);
    }
    else if (evt->whoami == UCI_LOGICAL_LINK_CLOSE_RSP)
    {
        ll_cls_handle(agg_sess, ctx, evt);
    }
    else if (evt->whoami == UCI_LOGICAL_LINK_GET_PARAM_RSP)
    {
        ll_get_param_handle(agg_sess, ctx, evt);
    }
    else
    {
        sess_comm_resp_handle(agg_sess, ctx, evt);
    }

    // it's safe to reclaim this ctx because we got response from UWBS
    if (mk_list_extract(&agg_sess->hng_lls, (mk_list_elem_t *)ctx))
    {
        UH_TRACE1("free ll:[%p]", (void *)ctx);
        uh_free(ctx);
    }

    return true;
}

bool uh_sess_broker_ntf(agg_sess_t *agg_sess, void *ctx, uh_cb_evt_t *evt)
{
    typedef bool (*ntf_handle_t)(agg_sess_t *agg_sess, uh_cb_evt_t *evt);

    typedef struct {
        uint16_t        key;
        ntf_handle_t    handle;
    } ntf_handle_map_t;

    static const ntf_handle_map_t ntf_handle_map[] = {
        {UCI_SESSION_INFO_NTF, comm_ntf_handle},
        {UCI_SESSION_DATA_XFER_STATUS_NTF, data_xfer_stat_ntf_handle},
        {UCI_VENDOR_RADAR_RAW_DATA_NTF, comm_ntf_handle},
        {UCI_VENDOR_DEBUG_CSI_NTF, comm_ntf_handle},
        {UCI_SESSION_STATUS_NTF, sess_stat_ntf_handle},
        {UCI_SESSION_DTPCM_CONFIG_NTF, comm_ntf_handle},
        {UCI_SESSION_ROLE_CHANGE_NTF, comm_ntf_handle},
        {UCI_LOGICAL_LINK_CREATE_NTF, ll_crt_ntf_handle},
        {UCI_LOGICAL_LINK_UWBS_CREATE_NTF, ll_uwbs_crt_ntf_handle},
        {UCI_LOGICAL_LINK_UWBS_CLOSE_NTF, ll_uwbs_cls_ntf_handle},
        {UCI_SESSION_UPDATE_CONTROLLER_MULTICAST_LIST_NTF, comm_ntf_handle},
    };

    if (evt->whoami == UCI_SESSION_DATA_CREDIT_NTF)
    {
        return data_credit_ntf_handle(agg_sess, ctx, evt);
    }
    else
    {
        for (int32_t i = 0; i < ARRAY_SIZE(ntf_handle_map); i++)
        {
            if (ntf_handle_map[i].key == evt->whoami)
            {
                return ntf_handle_map[i].handle(agg_sess, evt);
            }
        }
    }

    return false;
}

void uh_kick_sess(agg_sess_t *agg_sess)
{
    (void) agg_sess;
}
