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

#include "pack_vend.h"

uci_msg_pnode_t *uci_vend_set_user_data(uint8_t const *data, uint16_t len)
{
    return uci_pack_ctrl_pkt(UCI_VENDOR_USER_DEFINED_DATA_CMD, data, len);
}

uci_msg_pnode_t *uci_vend_get_bl_ver(void)
{
    return uci_pack_ctrl_pkt(UCI_VENDOR_GET_BL_VER_CMD, NULL, 0);
}

uci_msg_pnode_t *uci_vend_get_app_ver(void)
{
    return uci_pack_ctrl_pkt(UCI_VENDOR_GET_APP_VER_CMD, NULL, 0);
}

uci_msg_pnode_t *uci_vend_reboot(void)
{
    return uci_pack_ctrl_pkt(UCI_VENDOR_REBOOT_CMD, NULL, 0);
}

uci_msg_pnode_t *uci_vend_flash_open(uci_ops_sw_e op)
{
    return uci_pack_ctrl_pkt(UCI_VENDOR_DEBUG_FLASH_OPEN_CMD, (uint8_t[]){(uint8_t)op}, sizeof(op));
}

uci_msg_pnode_t *uci_vend_read_nvm(uint16_t tag, uint16_t len)
{
    UH_ASSERT(len > 0, "Invalid parameter");

    uint8_t buffer[sizeof(tag) + sizeof(len)];

    uint16_encode_le(tag, buffer);
    uint16_encode_le(len, &buffer[sizeof(tag)]);

    return uci_pack_ctrl_pkt(UCI_VENDOR_DEBUG_READ_NVM_CMD, buffer, sizeof(buffer));
}

uci_msg_pnode_t *uci_vend_write_nvm(uci_vend_nvm_wr_t *write)
{
    UH_ASSERT(write != NULL, "Invalid parameter");

    uint16_t w_tag = write->tag;
    uint16_t w_len = write->len;

    uint8_t *wr_buff = (uint8_t *)write;
    uint16_encode_le(w_tag, wr_buff);
    uint16_encode_le(w_len, wr_buff + sizeof(write->tag));

    return uci_pack_ctrl_pkt(UCI_VENDOR_DEBUG_WRITE_NVM_CMD, wr_buff, sizeof(uci_vend_nvm_wr_t) + w_len);
}

uci_msg_pnode_t *uci_vend_dxfer_security_enable(uci_ops_sw_e en)
{
    return uci_pack_ctrl_pkt(UCI_VENDOR_DATA_XFER_SECURITY_SET_CMD, (uint8_t[]){(uint8_t)en}, sizeof(en));
}

uci_msg_pnode_t *uci_vend_dxfer_start(uint32_t handle)
{
    uint8_t buffer[sizeof(handle)];
    uint32_encode_le(handle, buffer);

    return uci_pack_ctrl_pkt(UCI_VENDOR_DATA_XFER_START_CMD, buffer, sizeof(buffer));
}

uci_msg_pnode_t *uci_vend_dxfer_stop(uint32_t handle)
{
    uint8_t buffer[sizeof(handle)];
    uint32_encode_le(handle, buffer);

    return uci_pack_ctrl_pkt(UCI_VENDOR_DATA_XFER_STOP_CMD, buffer, sizeof(buffer));
}

uci_msg_pnode_t *uci_vend_dxfer_write(uint32_t handle, uint8_t const *data, uint16_t bytes)
{
    UH_ASSERT((data != NULL) && (bytes > 0), "Invalid parameter");

    uint16_t u_offset = sizeof(handle) + sizeof(bytes);

    uint16_t plen = u_offset + bytes * sizeof(uint8_t);
    UH_ASSERT(plen <= UCI_BUILD_MAX_STACK_BUF, "Internal buffer overflow");

    uint8_t buffer[UCI_BUILD_MAX_STACK_BUF];

    uint32_encode_le(handle, buffer);
    uint32_encode_le(bytes, &buffer[sizeof(handle)]);

    memcpy(&buffer[u_offset], data, bytes);

    return uci_pack_ctrl_pkt(UCI_VENDOR_DATA_XFER_WRITE_CMD, buffer, plen);
}

uci_msg_pnode_t *uci_vend_enter_shelf_mode(void)
{
    return uci_pack_ctrl_pkt(UCI_VENDOR_SHELF_MODE_CMD, NULL, 0);
}

uci_msg_pnode_t *uci_vend_set_rf_switcher(uint8_t switch_val)
{
    return uci_pack_ctrl_pkt(UCI_VENDOR_SET_RF_SWITCHER_CMD, &switch_val, sizeof(uint8_t));
}

