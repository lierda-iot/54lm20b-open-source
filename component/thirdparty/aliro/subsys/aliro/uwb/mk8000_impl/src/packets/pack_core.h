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

/**
 * @file    pack_core.h
 * @brief   Impl the APIs to pack UCI Messages about Core
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uci_packets
 * @{
 */

#ifndef _UCI_MSG_PACK_CORE_H_
#define _UCI_MSG_PACK_CORE_H_

#include "pack_helper.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Pack core parameter @ref DEV_LOW_POWER_MODE
 * @param[in]   mode low power mode that UWBS instance will be
 * @param[out]  out buffer to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref OPS_ENABLE
 * @return  size of TLV in bytes
 */
uint16_t uci_core_low_power_mode(uci_ops_sw_e mode, uint8_t *out, uint16_t n);

/**
 * @brief   Reset UWBS
 * @param[in]   code reset type, only 0
 * @warning You can NOT issue any command till you received event \ref UCI_CORE_DEVICE_STATE_NTF and it's state sets to \ref DEV_STATE_READY
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_core_dev_reset(uint8_t code);

/**
 * @brief   Get device infomation of UWBS
 * @note    Device information is described by @ref uci_dev_info_t
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_core_get_dev_info(void);

/**
 * @brief   Get capabilities of UWBS
 * @note    Device capabilities are described by @ref uci_dev_caps_t
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_core_get_caps_info(void);

/**
 * @brief   Configure parameters defined in @ref uci_dev_cfg_tag_e
 * @param[in]   tlvs tlv items
 * @param[in]   num number of @p tlvs and equals to the number of APIs uci_core_pack_* gets called
 * @param[in]   tlen lenght of @p tlvs in bytes
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_core_set_cfg(uint8_t const *tlvs, uint8_t num, uint16_t tlen);

/**
 * @brief   Get parameters defined in @ref uci_dev_cfg_tag_e
 * @param[in]   tags parameters list
 * @param[in]   num number of tags
 * @param[in]   tlen length of @p tags incase we got 2 octets IDs
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_core_get_cfg(uint8_t const *tags, uint8_t num, uint16_t tlen);

/**
 * @brief   Query timestamp of UWBS
 * @note    Device capabilities are described by @ref uci_uwbs_ts_t
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_core_query_ts(void);

#ifdef __cplusplus
}
#endif

#endif // _UCI_MSG_PACK_CORE_H_

/** @} */
