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

#include "uci_depack.h"

static uint8_t bypass_data_msg_handler(uint8_t const *data4, uint16_t len, uci_uwbs_dmsg_t *dmsg)
{
    uint8_t const *src = data4;
    uci_byp_dmsg_t *byp_dmsg = &dmsg->byp_dmsg;

    byp_dmsg->handle = uint32_decode_le(src);
    src += sizeof(byp_dmsg->handle);

    byp_dmsg->status = *src;
    src += sizeof(byp_dmsg->status);

    byp_dmsg->src = (uint8_t (*)[8])src;
    src += 8 * sizeof(uint8_t);

    byp_dmsg->seq_num = uint16_decode_le(src);
    src += sizeof(byp_dmsg->seq_num);

    byp_dmsg->data = src;

    if (src != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, src - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return byp_dmsg->status;
    }
}

static uint8_t ll_data_msg_handler(uint8_t const *data4, uint16_t len, uci_uwbs_dmsg_t *dmsg)
{
    uint8_t const *src = data4;
    uci_ll_dmsg_t *ll_dmsg = &dmsg->ll_dmsg;

    ll_dmsg->conn_id = uint32_decode_le(src);
    src += sizeof(ll_dmsg->conn_id);

    ll_dmsg->seq_num = uint16_decode_le(src);
    src += sizeof(ll_dmsg->seq_num);

    ll_dmsg->seq_num = uint16_decode_le(src);
    src += sizeof(ll_dmsg->seq_num);

    ll_dmsg->data = src;

    if (src != (data4 + len))
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, src - data4);
        return STATUS_PKT_NOT_EXPECTED;
    }
    else
    {
        return STATUS_OK;
    }
}

uint8_t uci_depack_data_msg(uint8_t const *data, uint16_t len, uci_uwbs_dmsg_t *dmsg)
{
    uint8_t dpf = DATA_PKT_DPF(data[0]);
    uint16_t pld_len = PKT_PLD_LEN(data[2], data[3]);
    uint8_t const *data4 = &data[4];

    if (pld_len + PKT_HDR_LEN != len)
    {
        UH_TRACE2("unexpected payload len:[%u], expect:[%u]", len, pld_len + PKT_HDR_LEN);
        return STATUS_PKT_NOT_EXPECTED;
    }

    if (dpf == DATA_MESSAGE_RCV)
    {
        return bypass_data_msg_handler(data4, pld_len, dmsg);
    }
    else if (dpf == LL_DATA_MESSAGE_RCV)
    {
        return ll_data_msg_handler(data4, pld_len, dmsg);
    }
    else
    {
        UH_TRACE1("UNKNOWN DPF:[0x%x]\r\n", dpf);
        return STATUS_PKT_KEY_UNKNOWN;
    }
}
