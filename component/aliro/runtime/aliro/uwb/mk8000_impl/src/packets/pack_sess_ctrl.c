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

#include "pack_sess_ctrl.h"

uci_msg_pnode_t *uci_sess_start(uint32_t handle)
{
    uint8_t buffer[sizeof(handle)];
    uint32_encode_le(handle, buffer);

    return uci_pack_ctrl_pkt(UCI_SESSION_START_CMD, buffer, sizeof(buffer));
}

uci_msg_pnode_t *uci_sess_stop(uint32_t handle)
{
    uint8_t buffer[sizeof(handle)];
    uint32_encode_le(handle, buffer);

    return uci_pack_ctrl_pkt(UCI_SESSION_STOP_CMD, buffer, sizeof(buffer));
}

uci_msg_pnode_t *uci_sess_get_rng_count(uint32_t handle)
{
    uint8_t buffer[sizeof(handle)];
    uint32_encode_le(handle, buffer);

    return uci_pack_ctrl_pkt(UCI_SESSION_GET_RANGING_COUNT_CMD, buffer, sizeof(buffer));
}

uci_msg_pnode_t *uci_sess_crt_ll(uint32_t handle, uci_llm_sel_e sel, uint8_t const dest[8], 
    bool msdu_set, uci_max_sdu_e tx, uci_max_sdu_e rx)
{
    uint8_t buffer[32];
    uint16_t u_offset;

    uint32_encode_le(handle, buffer);
    u_offset = 4;

    buffer[sizeof(handle)] = (uint8_t)sel;
    u_offset += 1;

    memcpy(&buffer[u_offset], dest, 8);
    u_offset += 8;

    if (msdu_set)
    {
        buffer[sizeof(handle)] = (uint8_t)tx | (uint8_t)rx << 4;
        u_offset += 1;
    }

    return uci_pack_ctrl_pkt(UCI_LOGICAL_LINK_CREATE_CMD, buffer, u_offset);
}

uci_msg_pnode_t *uci_sess_cls_ll(uint32_t conn_id)
{
    uint8_t buffer[sizeof(conn_id)];
    uint32_encode_le(conn_id, buffer);

    return uci_pack_ctrl_pkt(UCI_LOGICAL_LINK_CLOSE_CMD, buffer, sizeof(buffer));
}

uci_msg_pnode_t *uci_sess_get_ll_param(uint32_t conn_id)
{
    uint8_t buffer[sizeof(conn_id)];
    uint32_encode_le(conn_id, buffer);

    return uci_pack_ctrl_pkt(UCI_LOGICAL_LINK_GET_PARAM_CMD, buffer, sizeof(buffer));
}
