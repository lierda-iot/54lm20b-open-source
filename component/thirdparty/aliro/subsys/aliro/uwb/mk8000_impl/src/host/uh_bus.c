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
#include "uh_uwbs.h"
#include "uh_bus.h"

static mk_list_t buses = {
    .first = NULL,
    .last = NULL,
};

static iter_ops_e cmp_bus_id(mk_list_t *buses, void *_bus, va_list vl)
{
    (void) buses;

    uint32_t bid = (uint8_t)va_arg(vl, size_t);

    return (((bus_t *)_bus)->id == bid) ? UITER_STOP : UITER_CONTINUE;
}

static iter_ops_e cmp_uwbs_id(mk_list_t *miuwbs, void *_iuwbs, va_list vl)
{
    (void) miuwbs;

    uint32_t uid = (uint8_t)va_arg(vl, size_t);
    iuwbs_t *iuwbs = (iuwbs_t *)_iuwbs;

    return (iuwbs->uwbs.uid == uid) ? UITER_STOP : UITER_CONTINUE;
}

static bus_t *get_bus_inst(uint32_t bid)
{
    return uh_list_iter(&buses, cmp_bus_id, bid);
}

static iuwbs_t *get_iuwbs_inst(bus_t *bus, uint32_t uid)
{
    return uh_list_iter(&bus->miuwbs, cmp_uwbs_id, uid);
}

static iter_ops_e kick_uwbs_inst(mk_list_t *miuwbs, void *_iuwbs, va_list vl)
{
    (void) miuwbs;

    iuwbs_t *iuwbs = (iuwbs_t *)_iuwbs;
    uint32_t *next_ttw = va_arg(vl, uint32_t *);

    uint32_t ttw = uh_kick_uwbs(iuwbs);
    if (ttw < *next_ttw)
    {
        *next_ttw = ttw;
    }

    return UITER_CONTINUE;
}

static iter_ops_e kick_bus_inst(mk_list_t *buses, void *_bus, va_list vl)
{
    (void) buses;

    bus_t *bus = (bus_t *)_bus;
    uint32_t *next_ttw = va_arg(vl, uint32_t *);

    uh_list_iter(&bus->miuwbs, kick_uwbs_inst, next_ttw);

    if (bus->fg_pnode == NULL)
    {
        uint32_t key = uh_enter_critical();
        {
            bus->fg_pnode = (uci_msg_pnode_t *)mk_list_pop_front(&bus->pnodes);
        }
        uh_exit_critical(key);

        if (bus->fg_pnode == NULL)
        {
            return UITER_CONTINUE;
        }
    }

    uci_msg_pnode_t *pnode = bus->fg_pnode;
    iuwbs_t *iuwbs = (iuwbs_t *)(pnode->iuwbs);
    uwbs_t *uwbs = &iuwbs->uwbs;

    if (bus->pkt_fsm == PS_IDLE)
    {
        bus->fg_cnode = (uci_msg_cnode_t *)mk_list_pick(&pnode->cnodes);
        UH_ASSERT(bus->fg_cnode != NULL, "uwbs:[%u:%u] pnode:[%p] does not have a cnode", uwbs->bid, uwbs->uid, (void *)pnode);

        bus->pkt_fsm = PS_SENDING;
        bus->f.last_seg = (mk_list_next((mk_list_elem_t *)(bus->fg_cnode)) == NULL);

        uh_uwbs_send_started(iuwbs, pnode, bus->fg_cnode);
        if (*next_ttw == UINT32_MAX)
        {
            *next_ttw = UH_RESP_GUARD_TIMEOUT;
        }
        UH_TRACE(">>>>UART SEND: [%d] %02x %02x ...",bus->fg_cnode->len,*bus->fg_cnode->dump,*(bus->fg_cnode->dump+1));
        uh_send(uwbs->bid, uwbs->uid, bus->fg_cnode->dump, bus->fg_cnode->len);
    }
    else if (bus->f.seg_sent)
    {
        bus->f.seg_sent = 0;

        uci_msg_cnode_t *cnode = (uci_msg_cnode_t *)mk_list_next((mk_list_elem_t *)(bus->fg_cnode));
        if (cnode != NULL)
        {
            bus->fg_cnode = cnode;
            bus->f.last_seg = (mk_list_next((mk_list_elem_t *)(bus->fg_cnode)) == NULL);

            uh_send(uwbs->bid, uwbs->uid, bus->fg_cnode->dump, bus->fg_cnode->len);
        }
    }
    else if (bus->pkt_fsm == PS_SEND_CMPLT)
    {
        pkt_act_e act = uh_uwbs_next_move(iuwbs);
        if (act != UA_DO_NOTHING)
        {
            if (act == UA_SEND_NEXT)
            {
                uh_free_detch_pnodes(bus->fg_pnode);
                bus->fg_pnode = NULL;
            }
            else if (act == UA_RETRY_CURRENT)
            {
                // do nothing
            }

            bus->pkt_fsm = PS_IDLE;
            uh_req_to_sche();
        }
    }

    return UITER_CONTINUE;
}

static bus_t *create_bus_inst(uint32_t bid)
{
    bus_t *bus = uh_malloc(sizeof(bus_t));
    UH_TRACE3("bus:[%u] malloc bus:[%p] size:[%u]", bid, (void *)bus, sizeof(bus_t));

    if (bus != NULL)
    {
        bus->next = NULL;

        bus->id = bid;
        bus->fg_pnode = NULL;
        bus->pkt_fsm = PS_IDLE;
        bus->f.seg_sent = 0;
        bus->f.last_seg = 0;

        mk_list_init(&bus->pnodes);
        mk_list_init(&bus->miuwbs);

        uint32_t key = uh_enter_critical();
        {
            mk_list_push_back(&buses, (mk_list_elem_t *)bus);
        }
        uh_exit_critical(key);
    }

    return bus;
}

int32_t uh_bus_add_iuwbs(iuwbs_t *iuwbs)
{
    uwbs_t *uwbs = &iuwbs->uwbs;

    bus_t *bus = get_bus_inst(uwbs->bid);
    if (bus == NULL)
    {
        bus = create_bus_inst(uwbs->bid);
        if (bus == NULL)
        {
            return UEC_OUT_OF_MEMORY;
        }
    }

    if (get_iuwbs_inst(bus, uwbs->uid) != NULL)
    {
        return UEC_UWBS_DUPLICATED;
    }

    uint32_t key = uh_enter_critical();
    {
        mk_list_push_back(&bus->miuwbs, (mk_list_elem_t *)iuwbs);
    }
    uh_exit_critical(key);

    return UEC_SUCCESS;
}

void uh_bus_add_pnodes(iuwbs_t *iuwbs, uci_msg_pnode_t *first, uci_msg_pnode_t *last)
{
    uwbs_t *uwbs = &iuwbs->uwbs;
    bus_t *bus = get_bus_inst(uwbs->bid);
    UH_ASSERT(bus != NULL, "uwbs:[%u:%u] can not found it's bus instance", uwbs->bid, uwbs->uid);

    uint32_t key = uh_enter_critical();
    {
        mk_list_push_back_sublist(&bus->pnodes, (mk_list_elem_t *)first, (mk_list_elem_t *)last);
    }
    uh_exit_critical(key);

    uh_req_to_sche();
}

void uh_bus_free_pnodes_by(iuwbs_t *iuwbs, pnode_type_e ptype, void *oper)
{
    uwbs_t *uwbs = &iuwbs->uwbs;
    bus_t *bus = get_bus_inst(uwbs->bid);
    UH_ASSERT(bus != NULL, "uwbs:[%u:%u] can not found it's bus instance", uwbs->bid, uwbs->uid);

    uh_free_pnodes_by(&bus->pnodes, iuwbs, ptype, oper);

    uh_req_to_sche();
}

void uh_bus_free_fg_pnode(iuwbs_t *iuwbs)
{
    uwbs_t *uwbs = &iuwbs->uwbs;
    bus_t *bus = get_bus_inst(uwbs->bid);
    UH_ASSERT(bus != NULL, "uwbs:[%u:%u] can not found it's bus instance", uwbs->bid, uwbs->uid);

    if (bus->fg_pnode == NULL)
    {
        return ;
    }

    if (bus->fg_pnode->iuwbs == (void *)iuwbs)
    {
        uh_free_detch_pnodes(bus->fg_pnode);

        bus->fg_pnode = NULL;
        bus->fg_cnode = NULL;

        bus->pkt_fsm = PS_IDLE;
        bus->f.seg_sent = 0;
        bus->f.last_seg = 0;
    }
}

iuwbs_t *uh_bus_find_iuwbs(uint32_t bid, uint32_t uid)
{
    bus_t *bus = get_bus_inst(bid);
    if (bus == NULL)
    {
        return NULL;
    }

    iuwbs_t *iuwbs = get_iuwbs_inst(bus, uid);
    if (iuwbs == NULL)
    {
        return NULL;
    }

    return iuwbs;
}

bool uh_is_sending_pnode(iuwbs_t *iuwbs, pnode_type_e ptype, void *id)
{
    uwbs_t *uwbs = &iuwbs->uwbs;
    bus_t *bus = get_bus_inst(uwbs->bid);
    UH_ASSERT(bus != NULL, "uwbs:[%u:%u] can not found it's bus instance", uwbs->bid, uwbs->uid);

    if (bus->fg_pnode == NULL)
    {
        return false;
    }
    else if (bus->fg_pnode->iuwbs != (void *)iuwbs)
    {
        return false;
    }
    else if (ptype == PNODE_BY_IUWBS)
    {
        return (bus->fg_pnode->iuwbs == id);
    }
    else if (ptype == PNODE_BY_CTX)
    {
        return (bus->fg_pnode->ctx == id);
    }
    else // if (ptype == PNODE_BY_SID)
    {
        return (bus->fg_pnode->s_id == *(uint16_t *)id);
    }
}

void uh_bus_send_cmplt(uint32_t bid, uint32_t uid)
{
    bus_t *bus = get_bus_inst(bid);
    if (bus == NULL)
    {
        UH_TRACE2("uwbs:[%u:%u] counld not found, drop", bid, uid);
        return ;
    }

    iuwbs_t *iuwbs = get_iuwbs_inst(bus, uid);
    if (iuwbs == NULL)
    {
        UH_TRACE2("uwbs:[%u:%u] counld not found, drop", bid, uid);
        return ;
    }

    if (bus->f.last_seg)
    {
        bus->f.last_seg = 0;
        bus->pkt_fsm = PS_SEND_CMPLT;

        uh_uwbs_send_cmplt(iuwbs, bus->fg_pnode);
    }
    else
    {
        bus->f.seg_sent = 1;
    }

    uh_req_to_sche();
}

uint32_t uh_kick_bus(void)
{
    uint32_t next_ttw = UINT32_MAX;

    do {
        uh_list_iter(&buses, kick_bus_inst, &next_ttw);
    } while (uh_is_pending_to_sche());

    return next_ttw;
}
