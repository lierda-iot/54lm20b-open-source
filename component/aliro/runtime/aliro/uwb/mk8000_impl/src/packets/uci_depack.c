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

uint16_t uci_vfy_pkt_hdr_roughly(uint8_t const *data, uint16_t bytes)
{
    if (bytes < PKT_HDR_LEN)
    {
        return bytes;
    }

    uint8_t mt = PKT_MT(data[0]);
    if (mt == MT_DATA)
    {
        uint8_t dpf = DATA_PKT_DPF(data[0]);
        if ((dpf != DATA_MESSAGE_RCV) && (dpf != LL_DATA_MESSAGE_RCV))
        {
            return 1;
        }
    }
    else if ((mt == MT_RSP) || (mt == MT_NTF))
    {
        uint8_t gid = CTRL_PKT_GID(data[0]);
        if ((gid > GID_SESSION_CTRL) && (gid != GID_VENDOR))
        {
            return 1;
        }

        uint8_t oid = CTRL_PKT_OID(data[1]);
        if (((gid == GID_CORE) && (oid > OID_CORE_MAX))
            || ((gid == GID_SESSION_CFG) && (oid > OID_SESS_CFG_MAX))
            || ((gid == GID_SESSION_CTRL) && (oid > OID_SESS_CTRL_MAX))
            || ((gid == GID_VENDOR) && (oid > OID_VEND_MAX)))
        {
            return 2;
        }
    }
    else
    {
        return 1;
    }

    return 0;
}

uint16_t uci_vfy_pkt_bdy_roughly(uint8_t const *data, uint16_t bytes)
{
    uint16_t pld_len = PKT_PLD_LEN(data[2], data[3]);

    if (bytes < PKT_HDR_LEN)
    {
        UH_TRACE1("length of data [%u] less than size of UCI header, drop", bytes);
        return 0;
    }
    else if (pld_len == 0)
    {
        UH_TRACE0("payload length is zero, drop");
        return 0;
    }
    else if ((bytes - PKT_HDR_LEN) < pld_len)
    {
        UH_TRACE2("data length error, expect at least [%u] bytes but got [%u], drop", PKT_HDR_LEN + pld_len, bytes);
        return 0;
    }

    return (PKT_HDR_LEN + pld_len);
}
