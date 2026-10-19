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
 * @file    pack_vend.h
 * @brief   Impl the APIs to pack UCI Messages about Vendor extensions
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uci_packets
 * @{
 */

#ifndef _UCI_MSG_PACK_VEND_H_
#define _UCI_MSG_PACK_VEND_H_

#include "pack_helper.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Set data whatever user wants to
 * @param[in]   data message payload
 * @param[in]   len message length in bytes
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_vend_set_user_data(uint8_t const *data, uint16_t len);

/**
 * @brief   Get version of bootloader from UWBS
 * @note    Operation results are described by @ref uci_vend_bl_ver_t
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_vend_get_bl_ver(void);

/**
 * @brief   Get version of application from UWBS
 * @note    Operation results are described by @ref uci_vend_app_ver_t
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_vend_get_app_ver(void);

/**
 * @brief   Reboot the UWBS
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_vend_reboot(void);

/**
 * @brief   Open/Close the internal Flash
 * @param[in]   op 1 to open Flash and 0 to close Flash
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @note    open Flash first before any NVM operations and close it after all NVM operations are completed
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_vend_flash_open(uci_ops_sw_e op);

/**
 * @brief   Read parameter from NVM
 * @param[in]   tag parameter id
 * @param[in]   len exact length of parameter @p tag that stored in NVM
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @note    open Flash via @ref uci_vend_flash_open before this API gets called
 * @note    The query result is described by @ref uci_vend_nvm_t
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_vend_read_nvm(uint16_t tag, uint16_t len);

/**
 * @brief   Write parameter into NVM
 * @param[in]   write points to NVM parameter
 * @warning The @p write will be modified while the UCI Host runs on a big-endian system, becareful
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @note    open Flash via @ref uci_vend_flash_open before this API gets called
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_vend_write_nvm(uci_vend_nvm_wr_t *write);

/**
 * @brief   Set whether UWB data transmission is encrypted or not
 * @param[in]   en 1 to enable encryption and 0 to disable encryption.
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_vend_dxfer_security_enable(uci_ops_sw_e en);

/**
 * @brief   Start UWB data transmission
 * @param[in]   handle the session handle
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_vend_dxfer_start(uint32_t handle);

/**
 * @brief   Stop UWB data transmission
 * @param[in]   handle the session handle
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_vend_dxfer_stop(uint32_t handle);

/**
 * @brief   Data transfer write
 * @param[in]   handle session handle
 * @param[in]   data data pending to be sent
 * @param[in]   bytes length of data pending to be sent
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_vend_dxfer_write(uint32_t handle, uint8_t const *data, uint16_t bytes);

/**
 * @brief   Put the UWBS into shelf mode to save power
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event \n
 *          Exit from shelf mode will need external signal as well as way more time to wakeup
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_vend_enter_shelf_mode(void);


/**
 * @brief   Set the RF switcher to select antenna path on UWBS
 * @param[in]   switch_val switch selection value, passed directly to the RF switch control
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_vend_set_rf_switcher(uint8_t switch_val);

#ifdef __cplusplus
}
#endif

#endif // _UCI_MSG_PACK_VEND_H_

/** @} */
