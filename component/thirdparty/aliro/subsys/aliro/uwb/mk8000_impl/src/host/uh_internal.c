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

static bool sched_me = false;

void *uh_list_iter(mk_list_t *list, iter_ops_e(*cb)(mk_list_t *list, void *item, va_list vl), ...)
{
    if (list == NULL)
    {
        return NULL;
    }

    va_list vl;
    va_start(vl, cb);

    void *item = mk_list_pick(list);
    while (item != NULL)
    {
        // prefetch next item to make sure we can reach to the end of this list
        void *next = mk_list_next(item);

        // this item may be removed from list during the execution of cb
        if (cb(list, item, vl) == UITER_STOP)
        {
            break;
        }

        item = next;
    }

    va_end(vl);

    return item;
}

static iter_ops_e free_msg_cnode(mk_list_t *cnodes, void *_cnode, va_list vl)
{
    uci_msg_cnode_t *cnode = (uci_msg_cnode_t *)_cnode;
    mk_list_extract(cnodes, (mk_list_elem_t *)cnode);

    UH_TRACE1("cnode:[%p]", (void *)cnode);
    uh_free(cnode);

    return UITER_CONTINUE;
}

static void free_pnode(uwbs_t *uwbs, mk_list_t *pnodes, uci_msg_pnode_t *pnode)
{
    uint32_t key = uh_enter_critical();
    {
        mk_list_extract(pnodes, (mk_list_elem_t *)pnode);
    }
    uh_exit_critical(key);

    // pop the first cnode which allocated with pnode at the same time and free them together later
    // take a look at uci_pack_ctrl_pkt() to find out the detail
    (void) mk_list_pop_front(&pnode->cnodes);

    // the size of most of UCI Messages is less than 259 bytes and this means
    // they don't have cnodes and uh_list_iter() will return immediately
    uh_list_iter(&pnode->cnodes, free_msg_cnode);

    UH_TRACE3("uwbs:[%u:%u] pnode:[%p]", uwbs->bid, uwbs->uid, (void *)pnode);
    uh_free(pnode);
}

iter_ops_e free_pnode_by_iuwbs(mk_list_t *pnodes, void *_pnode, va_list vl)
{
    iuwbs_t *iuwbs = va_arg(vl, iuwbs_t *);

    uci_msg_pnode_t *pnode = (uci_msg_pnode_t *)_pnode;
    if (pnode->iuwbs == iuwbs)
    {
        free_pnode(&iuwbs->uwbs, pnodes, pnode);
    }

    return va_arg(vl, size_t);
}

iter_ops_e free_pnode_by_ctx(mk_list_t *pnodes, void *_pnode, va_list vl)
{
    iuwbs_t *iuwbs = va_arg(vl, iuwbs_t *);
    void *ctx = va_arg(vl, void *);

    uci_msg_pnode_t *pnode = (uci_msg_pnode_t *)_pnode;
    if ((pnode->iuwbs == iuwbs) && (pnode->ctx == ctx))
    {
        free_pnode(&iuwbs->uwbs, pnodes, pnode);
    }

    return UITER_CONTINUE;
}

iter_ops_e free_pnode_by_sid(mk_list_t *pnodes, void *_pnode, va_list vl)
{
    iuwbs_t *iuwbs = va_arg(vl, iuwbs_t *);
    uint16_t s_id = va_arg(vl, size_t);

    uci_msg_pnode_t *pnode = (uci_msg_pnode_t *)_pnode;
    if ((pnode->iuwbs == iuwbs) && (pnode->s_id == s_id))
    {
        free_pnode(&iuwbs->uwbs, pnodes, pnode);
        return UITER_CONTINUE;
    }

    // if we meet the first pnode which it's s_id is not the same with the target one
    return UITER_STOP;
}

void uh_free_detch_pnodes(uci_msg_pnode_t *pnodes)
{
    uci_msg_pnode_t *pnode = pnodes;
    while (pnode != NULL)
    {
        uci_msg_pnode_t *next = pnode->next;

        (void) mk_list_pop_front(&pnode->cnodes);

        uh_list_iter(&pnode->cnodes, free_msg_cnode);

        UH_TRACE1("pnode:[%p]", (void *)pnode);
        uh_free(pnode);

        pnode = next;
    }
}

void uh_free_pnodes_by(mk_list_t *pnodes, iuwbs_t *iuwbs, pnode_type_e ptype, void *oper)
{
    if (ptype == PNODE_BY_IUWBS)
    {
        uh_list_iter(pnodes, free_pnode_by_iuwbs, iuwbs, UITER_CONTINUE);
    }
    else if (ptype == PNODE_BY_CTX)
    {
        uh_list_iter(pnodes, free_pnode_by_ctx, iuwbs, oper);
    }
    else // if (ptype == PNODE_BY_SID)
    {
        uh_list_iter(pnodes, free_pnode_by_sid, iuwbs, *(uint16_t *)oper);
    }
}

uint32_t uh_calc_diff(uint32_t now, uint32_t begin)
{
    if (now >= begin)
    {
        return (now - begin);
    }
    else
    {
        return (UINT32_MAX - begin + now);
    }
}

void uh_req_to_sche(void)
{
    if (!sched_me)
    {
        sched_me = true;
        uh_sched_me();
    }
}

bool uh_is_pending_to_sche(void)
{
    volatile bool ret = sched_me;

    sched_me = false;

    return ret;
}
