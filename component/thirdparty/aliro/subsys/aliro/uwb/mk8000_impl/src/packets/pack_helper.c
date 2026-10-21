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

#include "pack_helper.h"

static void ctrl_pkt_cleanup(uci_msg_pnode_t *pnode)
{
    // pop the first cnode which allocated with pnode at the same time and free them together later
    (void) mk_list_pop_front(&pnode->cnodes);

    void *cnode = mk_list_pop_front(&pnode->cnodes);
    while (cnode != NULL)
    {
        UH_TRACE1("free cnode:[%p]", (void *)cnode);
        uh_free(cnode);

        cnode = mk_list_pop_front(&pnode->cnodes);
    }

    UH_TRACE1("free pnode:[%p]", (void *)pnode);
    uh_free(pnode);
}

static void data_pkt_cleanup(uci_msg_pnode_t *pnode)
{
    while (pnode != NULL)
    {
        uci_msg_pnode_t *next = pnode->next;

        UH_TRACE1("free pnode:[%p]", (void *)pnode);
        uh_free(pnode);

        pnode = next;
    }
}

uci_msg_pnode_t *uci_pack_ctrl_pkt(uint16_t cmd, uint8_t const *data, uint16_t bytes)
{
    if (data != NULL)
    {
        UH_ASSERT(bytes != 0, "Invalid parameter");
    }
    else
    {
        UH_ASSERT(bytes == 0, "Invalid parameter");
    }

    uint32_t offset = 0;
    uci_msg_pnode_t *pnode;
    uci_msg_cnode_t *cnode;

    do {
        uint16_t committed = (bytes <= MAX_CTRL_PKT_PLD_SIZE) ? bytes : MAX_CTRL_PKT_PLD_SIZE;
        uint16_t cbytes = sizeof(uci_msg_cnode_t) + PKT_HDR_LEN + committed;

        if (offset == 0)
        {
            // 1. we need to create a pnode for every UCI Message
            // 2. it's better to lower the risk of memory fragmentation and to execute more efficicency
            // 3. thus we malloc pnode and the very first cnode together as a single and continous memory
            pnode = uh_malloc(sizeof(uci_msg_pnode_t) + cbytes);
            UH_TRACE3("cmd:[0x%x] malloc pnode:[%p] size:[%u]", cmd, (void *)pnode, sizeof(mk_list_t) + cbytes);

            if (pnode == NULL)
            {
                UH_TRACE1("out of memory cmd:[0x%x] build failed", cmd);
                return NULL;
            }

            pnode->next = NULL;
            mk_list_init(&pnode->cnodes);

            cnode = (uci_msg_cnode_t *)((uint8_t *)&(pnode->cnodes) + sizeof(mk_list_t));
        }
        else
        {
            cnode = uh_malloc(cbytes);
            UH_TRACE2("malloc cnode:[%p] size:[%u]", (void *)cnode, cbytes);

            if (cnode == NULL)
            {
                UH_TRACE1("out of memory cmd:[0x%x] build failed", (uint16_t)cmd);
                ctrl_pkt_cleanup(pnode);

                return NULL;
            }
        }

        uint8_t *dump = (uint8_t *)(&cnode->dump + 1);

        // fill control packet header
        bool pbf = (bytes > MAX_CTRL_PKT_PLD_SIZE);
        dump[0] = ((cmd >> 8) & 0xFF) | (uint8_t)(pbf << 4);
        dump[1] = cmd & 0xFF;
        dump[2] = (committed >> 8) & 0xFF;
        dump[3] = committed & 0xFF;

        // fill payload part if needed
        if ((committed > 0) && (data != NULL))
        {
            memcpy(&dump[PKT_HDR_LEN], &data[offset], committed);
        }

        cnode->dump = (uint8_t const *)dump;
        cnode->len = PKT_HDR_LEN + committed;

        mk_list_push_back(&pnode->cnodes, (mk_list_elem_t *)cnode);

        offset += committed;
        bytes -= committed;
    } while (bytes > 0);

    return pnode;
}

uci_msg_pnode_t *uci_pack_byp_data_pkt(uint32_t conn_id, uint8_t dest[8], uint16_t seq_num,
        uint16_t bndry, uint8_t const *data, uint16_t bytes)
{
    #define BYPASS_DATA_MSG_HDR_LEN     16

    UH_ASSERT((dest != NULL) && (data != NULL) && (bytes != 0), "Invalid parameter");

    uint32_t offset = 0;
    uci_msg_pnode_t *first = NULL;
    uci_msg_pnode_t *last = NULL;

    while (bytes > 0)
    {
        uint16_t committed = ((bytes + BYPASS_DATA_MSG_HDR_LEN) <= bndry) ? bytes : (bndry - BYPASS_DATA_MSG_HDR_LEN);
        uint16_t cbytes = sizeof(uci_msg_cnode_t) + PKT_HDR_LEN + committed;

        uci_msg_pnode_t *pnode = uh_malloc(sizeof(uci_msg_pnode_t) + cbytes);
        UH_TRACE3("cmd:[0x%x] malloc pnode:[%p] size:[%u]", DATA_MESSAGE_SND, (void *)pnode, sizeof(mk_list_t) + cbytes);

        if (pnode == NULL)
        {
            data_pkt_cleanup(first);
            UH_TRACE1("out of memory cmd:[0x%x] build failed", DATA_MESSAGE_SND);

            return NULL;
        }

        pnode->next = NULL;

        if (offset == 0)
        {
            first = pnode;
            last = pnode;
        }
        else
        {
            last->next = pnode;
            last = pnode;
        }

        uci_msg_cnode_t *cnode = (uci_msg_cnode_t *)((uint8_t *)&(pnode->cnodes) + sizeof(mk_list_t));
        uint8_t *dump = (uint8_t *)(&cnode->dump + 1);

        // fill data packet header
        bool pbf = (bytes + BYPASS_DATA_MSG_HDR_LEN) > bndry;
        dump[0] = (uint8_t)(MT_DATA << 4) | pbf;
        dump[1] = DATA_MESSAGE_SND << 4;
        dump[2] = ((committed + BYPASS_DATA_MSG_HDR_LEN) >> 8) & 0xFF;
        dump[3] = (committed + BYPASS_DATA_MSG_HDR_LEN) & 0xFF;

        // fill data message header
        uint32_encode_le(conn_id, &dump[4]);
        memcpy(&dump[8], dest, 8);
        uint16_encode_le(seq_num, &dump[16]);
        uint16_encode_le(committed, &dump[18]);

        // fill application data part
        memcpy(&dump[20], &data[offset], committed);

        cnode->dump = dump;
        cnode->len = PKT_HDR_LEN + committed;

        mk_list_init(&pnode->cnodes);
        mk_list_push_back(&pnode->cnodes, (mk_list_elem_t *)cnode);

        offset += committed;
        bytes -= committed;
    }

    return first;
}

uci_msg_pnode_t *uci_pack_ll_data_pkt(uint32_t conn_id, uint16_t seq_num, uint16_t bndry, uint8_t const *data, uint16_t bytes)
{
    #define LL_DATA_MSG_HDR_LEN     8

    UH_ASSERT((data != NULL) && (bytes != 0), "Invalid parameter");

    uint32_t offset = 0;
    uci_msg_pnode_t *first = NULL;
    uci_msg_pnode_t *last = NULL;

    while (bytes > 0)
    {
        uint16_t committed = ((bytes + LL_DATA_MSG_HDR_LEN) <= bndry) ? bytes : (bndry - LL_DATA_MSG_HDR_LEN);
        uint16_t cbytes = sizeof(uci_msg_cnode_t) + PKT_HDR_LEN + committed;

        uci_msg_pnode_t *pnode = uh_malloc(sizeof(uci_msg_pnode_t) + cbytes);
        UH_TRACE3("cmd:[0x%x] malloc pnode:[%p] size:[%u]", LL_DATA_MESSAGE_SND, (void *)pnode, sizeof(mk_list_t) + cbytes);

        if (pnode == NULL)
        {
            data_pkt_cleanup(first);
            UH_TRACE1("out of memory cmd:[0x%x] build failed", LL_DATA_MESSAGE_SND);

            return NULL;
        }

        pnode->next = NULL;

        if (offset == 0)
        {
            first = pnode;
            last = pnode;
        }
        else
        {
            last->next = pnode;
            last = pnode;
        }

        uci_msg_cnode_t *cnode = (uci_msg_cnode_t *)((uint8_t *)&(pnode->cnodes) + sizeof(mk_list_t));
        uint8_t *dump = (uint8_t *)(&cnode->dump + 1);

        // fill data packet header
        bool pbf = (bytes + LL_DATA_MSG_HDR_LEN) > bndry;
        dump[0] = (uint8_t)(MT_DATA << 4) | pbf;
        dump[1] = LL_DATA_MESSAGE_SND << 4;
        dump[2] = ((committed + LL_DATA_MSG_HDR_LEN) >> 8) & 0xFF;
        dump[3] = (committed + LL_DATA_MSG_HDR_LEN) & 0xFF;

        // fill data message header
        uint32_encode_le(conn_id, &dump[4]);
        uint16_encode_le(seq_num, &dump[8]);
        uint16_encode_le(committed, &dump[10]);

        // fill application data part
        memcpy(&dump[12], &data[offset], committed);

        cnode->dump = dump;
        cnode->len = PKT_HDR_LEN + committed;

        mk_list_init(&pnode->cnodes);
        mk_list_push_back(&pnode->cnodes, (mk_list_elem_t *)cnode);

        offset += committed;
        bytes -= committed;
    }

    return first;
}

uint16_t uci_pack_tlv(uint16_t tag, uint8_t len, uint8_t const *val, uint8_t *buf, uint16_t n)
{
    UH_ASSERT((val != NULL) && (buf != NULL), "Invalid parameter");

    uint16_t offset = 0;

    if (tag <= UINT8_MAX)
    {
        UH_ASSERT((2 + len) <= n, "Buffer overflow");
        buf[offset++] = tag & 0xFF;
        buf[offset++] = len;
    }
    else
    {
        UH_ASSERT((3 + len) <= n, "Buffer overflow");

        // TODO extended IDs maybe in big-endian
        buf[offset++] = (tag >> 8) & 0xFF;
        buf[offset++] = tag & 0xFF;
        buf[offset++] = len;
    }

    // the length of most of parameters is 1 or 2
    for (int32_t i = 0; i < len; i++)
    {
        buf[offset++] = val[i];
    }

    return offset;
}

int32_t uci_parse_tlvs(uint16_t num, uint8_t const *data, uint32_t len, void (*callback)(uci_param_tlv_t *tlv))
{
    UH_ASSERT((data != NULL) && (callback != NULL), "Invalid parameter");

    uint8_t const *src = data;

    for (uint32_t i = 0; i < num; i++)
    {
        uci_param_tlv_t tlv;

        if ((*src >= 0xE0) && (*src <= 0xE2))
        {
            // TODO extended IDs maybe in big-endian
            tlv.tag = (uint16_t)((*src << 8) | *(src + 1));
            src += 2;
        }
        else
        {
            tlv.tag = *src;
            src += 1;
        }

        tlv.len = *src;
        tlv.value = src + 1;

        src += (1 + tlv.len);

        callback(&tlv);
    }

    return ((src - data) == len) ? STATUS_OK : STATUS_PKT_NOT_EXPECTED;
}

uint16_t uci_fetch_tags_from_tlvs(uint8_t const *tlvs, uint16_t tlen, uint8_t *tags, uint16_t n)
{
    UH_ASSERT((tlvs != NULL) && (tlen > 0) && (tags != NULL), "Invalid parameter");

    uint16_t i_offset = 0;
    uint16_t o_offset = 0;
    uint16_t no_of_tags = 0;

    while (i_offset < tlen)
    {
        // TODO extended IDs maybe in big-endian
        if ((tlvs[i_offset] >= 0xE0) && (tlvs[i_offset] <= 0xE2))
        {
            UH_ASSERT((o_offset + 1) < n, "Buffer overflow");
            tags[o_offset++] = tlvs[i_offset++];
            tags[o_offset++] = tlvs[i_offset++];
        }
        else
        {
            UH_ASSERT(o_offset < n, "Buffer overflow");
            tags[o_offset++] = tlvs[i_offset++];
        }

        i_offset += 1 + tlvs[i_offset];
        no_of_tags++;
    }

    return no_of_tags;
}
