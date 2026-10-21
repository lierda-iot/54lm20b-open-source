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

#include "pack_core.h"

uint16_t uci_core_low_power_mode(uci_ops_sw_e mode, uint8_t *out, uint16_t n)
{
    return uci_pack_tlv((uint16_t)DEV_LOW_POWER_MODE, 1, (uint8_t[]){(uint8_t)mode}, out, n);
}

uci_msg_pnode_t *uci_core_dev_reset(uint8_t code)
{
    return uci_pack_ctrl_pkt(UCI_CORE_DEVICE_RESET_CMD, &code, sizeof(code));
}

uci_msg_pnode_t *uci_core_get_dev_info(void)
{
    return uci_pack_ctrl_pkt(UCI_CORE_GET_DEVICE_INFO_CMD, NULL, 0);
}

uci_msg_pnode_t *uci_core_get_caps_info(void)
{
    return uci_pack_ctrl_pkt(UCI_CORE_GET_CAPS_INFO_CMD, NULL, 0);
}

uci_msg_pnode_t *uci_core_set_cfg(uint8_t const *tlvs, uint8_t num, uint16_t tlen)
{
    UH_ASSERT((tlvs != NULL) && (num > 0) && (tlen >= num), "Invalid parameter");

    uint16_t plen = sizeof(num) + tlen;
    UH_ASSERT(plen <= UCI_BUILD_MAX_STACK_BUF, "Internal buffer overflow");

    uint8_t buffer[UCI_BUILD_MAX_STACK_BUF];

    buffer[0] = num;
    memcpy(&buffer[1], tlvs, tlen);

    return uci_pack_ctrl_pkt(UCI_CORE_SET_CONFIG_CMD, buffer, plen);
}

uci_msg_pnode_t *uci_core_get_cfg(uint8_t const *tags, uint8_t num, uint16_t tlen)
{
    UH_ASSERT((tags != NULL) && (num > 0) && (tlen >= num), "Invalid parameter");

    uint16_t plen = sizeof(num) + tlen;
    UH_ASSERT(plen <= UCI_BUILD_MAX_STACK_BUF, "Internal buffer overflow");

    uint8_t buffer[UCI_BUILD_MAX_STACK_BUF];

    buffer[0] = num;
    memcpy(&buffer[sizeof(num)], tags, tlen);

    return uci_pack_ctrl_pkt(UCI_CORE_GET_CONFIG_CMD, buffer, plen);
}

uci_msg_pnode_t *uci_core_query_ts(void)
{
    return uci_pack_ctrl_pkt(UCI_CORE_QUERY_UWBS_TIMESTAMP_CMD, NULL, 0);
}
