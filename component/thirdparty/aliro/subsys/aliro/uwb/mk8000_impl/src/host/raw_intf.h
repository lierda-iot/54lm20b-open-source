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
 * @file    raw_intf.h
 * @brief   Define low-level APIs to interact with UWBS
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uh_intf
 * @{
 */

#ifndef _UCI_HOST_RAW_INTF_H_
#define _UCI_HOST_RAW_INTF_H_

#include "uh_defs.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Get device infomation of UWBS
 * @param[in]   uwbs UWBS instance
 * @note    Device information is described by @ref uci_dev_info_t
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_core_get_dev_info(uwbs_t *uwbs);

/**
 * @brief   Get capabilities of UWBS
 * @param[in]   uwbs UWBS instance
 * @note    Device capabilities are described by @ref uci_dev_caps_t
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_core_get_caps_info(uwbs_t *uwbs);

/**
 * @brief   Configure parameters defined in @ref uci_dev_cfg_tag_e
 * @param[in]   uwbs UWBS instance
 * @param[in]   tlvs tlv items
 * @param[in]   num number of @p tlvs and equals to the number of APIs uci_core_pack_* gets called
 * @param[in]   tlen lenght of @p tlvs in bytes
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_core_set_cfg(uwbs_t *uwbs, uint8_t const *tlvs, uint8_t num, uint16_t tlen);

/**
 * @brief   Get parameters defined in @ref uci_dev_cfg_tag_e
 * @param[in]   uwbs UWBS instance
 * @param[in]   tags parameters list
 * @param[in]   num number of tags
 * @param[in]   tlen length of @p tags incase we got 2 octets IDs
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_core_get_cfg(uwbs_t *uwbs, uint8_t const *tags, uint8_t num, uint16_t tlen);

/**
 * @brief   Query timestamp of UWBS
 * @param[in]   uwbs UWBS instance
 * @note    Device capabilities are described by @ref uci_uwbs_ts_t
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_core_query_ts(uwbs_t *uwbs);

/**
 * @brief   Destroy the specified session
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be destroyed
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_deinit(uwbs_t *uwbs, uint32_t handle);

/**
 * @brief   Configure parameters defined in @ref uci_app_cfg_tag_e
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be set
 * @param[in]   tlvs tlv items
 * @param[in]   num number of @p tlvs and equals to the number of APIs uci_sess_* gets called
 * @param[in]   tlen lenght of @p tlvs in bytes
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_set_app_cfg(uwbs_t *uwbs, uint32_t handle, uint8_t const *tlvs, uint8_t num, uint16_t tlen);

/**
 * @brief   Get parameters defined in @ref uci_app_cfg_tag_e
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be queried
 * @param[in]   tags parameters list
 * @param[in]   num number of tags
 * @param[in]   tlen length of @p tags incase we got 2 octets IDs
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_get_app_cfg(uwbs_t *uwbs, uint32_t handle, uint8_t const *tags, uint8_t num, uint16_t tlen);

/**
 * @brief   Get the number of sessions created for this UWBS
 * @param[in]   uwbs UWBS instance
 * @note    Operation results are described by @ref uci_sess_count_t
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_get_count(uwbs_t *uwbs);

/**
 * @brief   Get the status of the specified handle
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be queried
 * @note    The obtained result is described by @ref uci_sess_state_t, and the session state is described by @ref uci_sess_state_e
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_get_state(uwbs_t *uwbs, uint32_t handle);

/**
 * @brief   Update the multicast address list of the specified handle
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be updated
 * @param[in]   type update type, add or delete
 * @param[in]   controlee the multicast object to be updated
 * @param[in]   num number of multicast to be updated
 * @note    UWBS first responds to the update request result, and then informs the update result through @ref uci_sess_mcast_t
 * @note    According to the UCI Spec @p num must not greater than 8 nor smaller than 1
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_upd_cntrlr_mcast_list(uwbs_t *uwbs, uint32_t handle,
    uci_mcast_upd_type_e type, uci_mcast_ctrlee_t const *controlee, uint8_t num);

/**
 * @brief   Configure the active ranging round indexes of a DT-Anchor within a Ranging Block
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be updated
 * @param[in]   rr ranging rounds configuration
 * @param[in]   num no. of ranging rounds in which a UWBS is active as DT-Anchor
 * @note    Operation results are described by @ref uci_sess_dt_anch_rr_t
 * @warning In SESSION_STATE_IDLE, this interface shall be call to configure the DT-Anchor active ranging rounds before the SESSION_START_CMD is executed
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_upd_dt_anch_rrs(uwbs_t *uwbs, uint32_t handle, uci_upd_dt_anch_rr_t *rr, uint8_t num);

/**
 * @brief   Configure the active ranging round indexes of a DT-Tag within a Ranging Block
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be updated
 * @param[in]   indexes list of the @p rounds active ranging round indexes where the UWBS shall listen for DL-TDoA messages from DT-Anchors
 * @param[in]   rounds no. of ranging rounds in which a UWBS is active as DT-Tag
 * @note    Operation results are described by @ref uci_sess_dt_tag_rr_t
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_upd_dt_tag_rrs(uwbs_t *uwbs, uint32_t handle, uint8_t const *indexes, uint8_t rounds);

/**
 * @brief   Query the max Application Data size which the UWBS is able to send within one Ranging Round
 * @param[in]   uwbs UWBS instance
 * @param[in]   conn_id the connection identifier
 * @note    Operation results are described by @ref uci_sess_q_rng_dsize_t
 * @warning Please note the fowllowing limitions    \n
 *          - This command can only be sent if the Session State is active
 *          - sutiable for Ranging with in-band data session
 *          - Host shall not send a DATA_MESSAGE_SND/LL_DATA_MESSAGE_SND with \n
 *              an Application Data Size larger than the size reported in SESSION_QUERY_DATA_SIZE_IN_RANGING_RSP
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_q_dsize_in_rng(uwbs_t *uwbs, uint32_t conn_id);

/**
 * @brief   Setting the configuration of a Controller of Hybrid UWB Scheduling
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be updated
 * @param[in]   phases List
 * @param[in]   num Number of CFP or CAP Phases inside the HUS ranging round
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_set_hus_cntrlr_cfg(uwbs_t *uwbs, uint32_t handle, uci_hus_cntrlr_cfg_t const *phases, uint8_t num);

/**
 * @brief   Setting the configuration of a Controlee of Hybrid UWB Scheduling
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be updated
 * @param[in]   handles Session Handle of the Phase
 * @param[in]   num Number of CFP or CAP Phases inside the HUS ranging round
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_set_hus_cntrlee_cfg(uwbs_t *uwbs, uint32_t handle, uint32_t const *handles, uint8_t num);

/**
 * @brief   Manage and control the scheduling for a dedicated data transfer
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be updated
 * @param[in]   rept automatic data transfer extension
 * @param[in]   ext_addr mac address is extended or short
 * @param[in]   bitmap slot bitmap size
 * @param[in]   dtpml  configuration of data transmission slots
 * @param[in]   num Number of @p dtmpl
 * @warning Please note the following limitations
 *          - Apply to controller only
 *          - The Host shall not send a new SESSION_DTPCM_CONFIG_CMD command until it receives the SESSION_DTPCM_CONFIG_NTF for previous command sent
 *          - It applies to the Session Types of 0x02 (Dedicated Data transfer session) and 0x04 (In-band data Secondary Session)
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_dtpcm_cfg(uwbs_t *uwbs, uint32_t handle, bool rept, bool ext_addr,
    uci_dtpcm_bitmap_e bitmap, uci_dtpcm_dtpml_t const *dtpml, uint8_t num);

/**
 * @brief   Start session
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be started
 * @note    UWBS first responds to the update request result, and then informs the ranging result through @ref uci_sess_info_ntf_t
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_start(uwbs_t *uwbs, uint32_t handle);

/**
 * @brief   Stop session
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be stopped
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_stop(uwbs_t *uwbs, uint32_t handle);

/**
 * @brief   Query the number of ranging count for a specified handle
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be queried
 * @note    The query result is described by @ref uci_sess_rng_cnt_t
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_get_rng_count(uwbs_t *uwbs, uint32_t handle);

/**
 * @brief   Set data whatever user wants to
 * @param[in]   uwbs UWBS instance
 * @param[in]   data message payload
 * @param[in]   len message length in bytes
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_vend_set_user_data(uwbs_t *uwbs, uint8_t const *data, uint16_t len);

/**
 * @brief   Get version of bootloader from UWBS
 * @param[in]   uwbs UWBS instance
 * @note    Operation results are described by @ref uci_vend_bl_ver_t
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_vend_get_bl_ver(uwbs_t *uwbs);

/**
 * @brief   Get version of application from UWBS
 * @param[in]   uwbs UWBS instance
 * @note    Operation results are described by @ref uci_vend_app_ver_t
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_vend_get_app_ver(uwbs_t *uwbs);

/**
 * @brief   Reboot the UWBS
 * @param[in]   uwbs UWBS instance
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_vend_reboot(uwbs_t *uwbs);

/**
 * @brief   Open/Close the internal Flash
 * @param[in]   uwbs UWBS instance
 * @param[in]   op 1 to open Flash and 0 to close Flash
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @note    open Flash first before any NVM operations and close it after all NVM operations are completed
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_vend_flash_open(uwbs_t *uwbs, uci_ops_sw_e op);

/**
 * @brief   Read parameter from NVM
 * @param[in]   uwbs UWBS instance
 * @param[in]   tag parameter id
 * @param[in]   len exact length of parameter @p tag that stored in NVM
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @note    open Flash via @ref uci_vend_flash_open before this API gets called
 * @note    The query result is described by @ref uci_vend_nvm_t
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_vend_read_nvm(uwbs_t *uwbs, uint16_t tag, uint16_t len);

/**
 * @brief   Write parameter into NVM
 * @param[in]   uwbs UWBS instance
 * @param[in]   write points to NVM parameter
 * @warning The @p write will be modified while the UCI Host runs on a big-endian system, becareful
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @note    open Flash via @ref uci_vend_flash_open before this API gets called
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_vend_write_nvm(uwbs_t *uwbs, uci_vend_nvm_wr_t *write);

/**
 * @brief   Put the UWBS into shelf mode to save power
 * @param[in]   uwbs UWBS instance
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event \n
 *          Exit from shelf mode will need external signal as well as way more time to wakeup
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_vend_enter_shelf_mode(uwbs_t *uwbs);

/**
 * @brief   Set the RF switcher to select antenna path on UWBS
 * @param[in]   uwbs UWBS instance
 * @param[in]   switch_val switch selection value, passed directly to the RF switch control
 * @warning Make sure the @p uwbs has implemented this command, otherwise you will get a timeout event
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_vend_set_rf_switcher(uwbs_t *uwbs, uint8_t switch_val);

/**
 * @brief   API event enum to string
 * @param[in]   whoami
 * @return  name in string
 */
const char *uh_whoami_to_string(uint16_t whoami);

#ifdef __cplusplus
}
#endif

#endif // _UCI_HOST_RAW_INTF_H_

/** @} */
