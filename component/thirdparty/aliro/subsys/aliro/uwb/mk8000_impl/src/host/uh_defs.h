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
 * @file    uh_defs.h
 * @brief   Define structs and enums which are exposed to upper layer
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uh_intf
 * @{
 */

#ifndef _UCI_HOST_DEFS_H_
#define _UCI_HOST_DEFS_H_

#include "../packets/packets_defs.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief error codes for UCI Host
 */
typedef enum {
    UEC_SUCCESS             = 0,        /*!< Function successfully executed */
    UEC_OUT_OF_MEMORY       = 0xFF00,   /*!< @ref uh_malloc return NULL, insufficient memory */
    UEC_PARAM_INVALID,                  /*!< Invalid Parameter */
    UEC_ERR_INTERNAL,                   /*!< Internal error, variables that managed by UCI Host may be corrupted */
    UEC_BUS_NOT_FOUND,                  /*!< Bus instance does not found */
    UEC_UWBS_NOT_FOUND,                 /*!< UWBS instance does not exist */
    UEC_UWBS_DUPLICATED,                /*!< There are UWBS instances have the same IDs */
    UEC_UWBS_STATE_ERR,                 /*!< UWBS instance is in error state */
    UEC_UWBS_STATE_RESET,               /*!< UWBS is in reset state */
    UEC_INTL_SLOTS_OVERFLOW,            /*!< The UWBS instance can not process any request any more */
    UEC_ADDR_NON_ALIGNED,               /*!< The provided address was not 4-bytes aligned */
    UEC_SESS_NOT_FOUND,                 /*!< Session handle not found */
    UEC_SESS_STATE_ERR,                 /*!< The session in a invalid state */
    UEC_LL_NOT_FOUND,                   /*!< Logical link handle not found */
    UEC_LL_NOT_ALLOW_TO_SEND,           /*!< Logical link not allow to send data message */
    UEC_SEGT_BUFF_NOT_NULL,             /*!< The @ref iuwbs_t::s_buff has been assigned. For uplink comms */
    UEC_REASM_OVERFLOW,                 /*!< The @ref iuwbs_t::s_buff is too small to reassemble UCI Message segmentations */
    UEC_REASM_INCMPLT,                  /*!< We lost partial segmentations of last UCI Message and have to drop all received data and start receiving new one */
    UEC_REASM_TIMEOUT,                  /*!< Can't reassemble an integrity UCI Message in time */
} uh_err_codes_e;

/**
 * @brief   Identity of UWBS events, @ref uh_cb_evt_t::whoami
 */
typedef enum {
    // core
    UH_CORE_DEV_RESET           = UCI_CORE_DEVICE_RESET_RSP,        /*!< @ref uci_core_dev_reset */
    UH_CORE_DEV_STATUS_NTF      = UCI_CORE_DEVICE_STATE_NTF,        /*!< @ref uci_dev_stat_ntf_t */
    UH_CORE_GET_DEV_INFO        = UCI_CORE_GET_DEVICE_INFO_RSP,     /*!< @ref uci_core_get_dev_info */
    UH_CORE_GET_CAPS_INFO       = UCI_CORE_GET_CAPS_INFO_RSP,       /*!< @ref uci_core_get_caps_info */
    UH_CORE_SET_CFG             = UCI_CORE_SET_CONFIG_RSP,          /*!< @ref uci_core_set_cfg */
    UH_CORE_GET_CFG             = UCI_CORE_GET_CONFIG_RSP,          /*!< @ref uci_core_get_cfg */
    UH_CORE_GENERIC_ERR_NTF     = UCI_CORE_GENERIC_ERROR_NTF,       /*!< @ref uci_ger_err_ntf_t */
    UH_CORE_QUERY_UWBS_TS       = UCI_CORE_QUERY_UWBS_TIMESTAMP_RSP,/*!< @ref uci_core_query_ts */

    // session configure
    UH_SESS_INIT                = UCI_SESSION_INIT_RSP,             /*!< @ref uci_sess_init */
    UH_SESS_DEINIT              = UCI_SESSION_DEINIT_RSP,           /*!< @ref uci_sess_deinit */
    UH_SESS_STATUS_NTF          = UCI_SESSION_STATUS_NTF,           /*!< @ref uci_sess_stat_ntf_t */
    UH_SESS_SET_APP_CFG         = UCI_SESSION_SET_APP_CONFIG_RSP,   /*!< @ref uci_sess_set_app_cfg */
    UH_SESS_GET_APP_CFG         = UCI_SESSION_GET_APP_CONFIG_RSP,   /*!< @ref uci_sess_get_app_cfg */
    UH_SESS_GET_CNT             = UCI_SESSION_GET_COUNT_RSP,        /*!< @ref uci_sess_get_count */
    UH_SESS_GET_STATE           = UCI_SESSION_GET_STATE_RSP,        /*!< @ref uci_sess_get_state */
    UH_SESS_UPD_MCAST_LIST      = UCI_SESSION_UPDATE_CONTROLLER_MULTICAST_LIST_RSP,
                                                                    /*!< @ref uci_sess_upd_cntrlr_mcast_list */
    UH_SESS_MCAST_STATUS_NTF    = UCI_SESSION_UPDATE_CONTROLLER_MULTICAST_LIST_NTF,
                                                                    /*!< @ref uci_sess_mcast_ntf_t */
    UH_SESS_UPD_DT_TAG_RR       = UCI_SESSION_UPDATE_DT_TAG_RANGING_ROUNDS_RSP,
                                                                    /*!< @ref uci_sess_upd_dt_tag_rrs */
    UH_SESS_QUERY_DSIZE_RR      = UCI_SESSION_QUERY_DATA_SIZE_IN_RANGING_RSP,
                                                                    /*!< @ref uci_sess_q_dsize_in_rng */
    UH_SESS_SET_HUS_CNTRLR_CFG  = UCI_SESSION_SET_HUS_CONTROLLER_CONFIG_RSP,
                                                                    /*!< @ref uci_sess_set_hus_cntrlr_cfg */
    UH_SESS_SET_HUS_CNTRLEE_CFG = UCI_SESSION_SET_HUS_CONTROLEE_CONFIG_RSP,
                                                                    /*!< @ref uci_sess_set_hus_cntrlee_cfg */

    // session control
    UH_SESS_START               = UCI_SESSION_START_RSP,            /*!< @ref uci_sess_start */
    UH_SESS_INFO_NTF            = UCI_SESSION_INFO_NTF,             /*!< @ref uci_sess_info_ntf_t */
    UH_SESS_STOP                = UCI_SESSION_STOP_RSP,             /*!< @ref uci_sess_stop */
    UH_SESS_GET_RANGING_CNT     = UCI_SESSION_GET_RANGING_COUNT_RSP,/*!< @ref uci_sess_get_rng_count */
    UH_SESS_DCREDIT_NTF         = UCI_SESSION_DATA_CREDIT_NTF,      /*!< @ref uci_sess_dcredit_ntf_t */
    UH_SESS_DXFER_STATUS_NTF    = UCI_SESSION_DATA_XFER_STATUS_NTF, /*!< @ref uci_sess_dxfer_stat_ntf_t */
    UH_SESS_ROLE_CHANGE_NTF     = UCI_SESSION_ROLE_CHANGE_NTF,      /*!< @ref uci_sess_role_chg_ntf_t */
    UH_SESS_CRT_LL              = UCI_LOGICAL_LINK_CREATE_RSP,      /*!< @ref uci_sess_crt_ll */
    UH_SESS_CRT_LL_NTF          = UCI_LOGICAL_LINK_CREATE_NTF,      /*!< @ref uci_sess_crt_ll_ntf_t */
    UH_SESS_CLS_LL              = UCI_LOGICAL_LINK_CLOSE_RSP,       /*!< @ref uci_sess_cls_ll */
    UH_SESS_LL_UWBS_CLS_NTF     = UCI_LOGICAL_LINK_UWBS_CLOSE_NTF,  /*!< @ref uci_sess_ll_uwbs_cls_ntf_t */
    UH_SESS_CRT_LL_UWBS_NTF     = UCI_LOGICAL_LINK_UWBS_CREATE_NTF, /*!< @ref uci_sess_ll_uwbs_crt_ntf_t */
    UH_SESS_GET_LL_PARAM        = UCI_LOGICAL_LINK_GET_PARAM_RSP,   /*!< @ref uci_sess_get_ll_param */

    // vendor extension
    UH_VEND_SET_USER_DATA       = UCI_VENDOR_USER_DEFINED_DATA_RSP, /*!< @ref uci_vend_set_user_data */
    UH_VEND_USER_DATA_NTF       = UCI_VENDOR_USER_DEFINED_DATA_NTF, /*!< @ref uci_vend_user_data_ntf_t */
    UH_VEND_GET_BL_VER          = UCI_VENDOR_GET_BL_VER_RSP,        /*!< @ref uci_vend_get_bl_ver */
    UH_VEND_GET_APP_VER         = UCI_VENDOR_GET_APP_VER_RSP,       /*!< @ref uci_vend_get_app_ver */
    UH_VEND_REBOOT              = UCI_VENDOR_REBOOT_RSP,            /*!< @ref uci_vend_reboot */
    UH_VEND_ENTER_SHELF_MODE    = UCI_VENDOR_SHELF_MODE_RSP,        /*!< @ref uci_vend_enter_shelf_mode */
    UH_VEND_FLASH_OPEN          = UCI_VENDOR_DEBUG_FLASH_OPEN_RSP,  /*!< @ref uci_vend_flash_open */
    UH_VEND_READ_NVM            = UCI_VENDOR_DEBUG_READ_NVM_RSP,    /*!< @ref uci_vend_read_nvm */
    UH_VEND_WRITE_NVM           = UCI_VENDOR_DEBUG_WRITE_NVM_RSP,   /*!< @ref uci_vend_write_nvm */
    UH_VEND_RADAR_RDATA_NTF     = UCI_VENDOR_RADAR_RAW_DATA_NTF,    /*!< @ref uci_vend_radar_rdata_ntf_t */
    UH_VEND_DEBUG_CSI_INFO_NTF  = UCI_VENDOR_DEBUG_CSI_NTF,         /*!< @ref uci_vend_debug_csi_ntf_t */
    UH_VEND_SET_RF_SWITCHER     = UCI_VENDOR_SET_RF_SWITCHER_RSP,   /*!< @ref uci_vend_set_rf_switcher */

    // Non UCI-Specified Events
    UH_SESS_BYP_DATA_NTF        = 0xFFFD,   /*!< @ref uci_byp_dmsg_t */
    UH_SESS_LL_DATA_NTF         = 0xFFFE,   /*!< @ref uci_ll_dmsg_t */
} uh_whoami_map_e;

/**
 * @brief   Event types of callback @ref uh_cb_evt_t::type
 */
typedef enum {
    UH_CB_EVT_IRET      = 0,    /*!< UCI Host APIs event */
    UH_CB_EVT_NTF,              /*!< UWBS Notification */
    UH_CB_EVT_DATA,             /*!< Data message */
} uh_cb_type_e;

/**
 * @brief   UCI Host reassemble status notification
 */
typedef struct {
    int32_t         status;     /*!< Reassemble status, refer to @ref uh_err_codes_e */
    uint16_t        key;        /*!< Key of UCI Messages */
} uh_reasm_stat_t;

/**
 * @brief   UCI Host callback events structure
 */
typedef struct {
    uint8_t     type;       /*!< Event type, @ref uh_cb_type_e */
    uint8_t     status;     /*!< The api request result or notification status from UWBS, @ref uci_stat_e */
    uint16_t    whoami;     /*!< Identifies which event triggers the callback, @ref uh_whoami_map_e */

    union {
        uci_uwbs_resp_t const   *resp;      /*!< UCI API execution result include response from UWBS and UCI Host itself */
        uci_uwbs_ntf_t const    *ntf;       /*!< UWBS Notification */
        uci_uwbs_dmsg_t const   *dmsg;      /*!< Data message */
    } u;
} uh_cb_evt_t;

/**
 * @brief   @ref uwbs_t forward declaration
 */
typedef struct _uwbs uwbs_t;

/**
 * @brief   UWBS event callback
 * @param[in]   uwbs UWBS instance
 * @param[in]   evt callback event
 */
typedef void (*uwbs_cb_t)(uwbs_t *uwbs, uh_cb_evt_t const *evt);

/**
 * @brief   UWBS session callback
 * @param[in]   uwbs UWBS instance
 * @param[in]   s_id session id
 * @param[in]   handle session handle or connection identifier
 * @param[in]   evt callback event
 */
typedef void (*sess_cb_t)(uwbs_t *uwbs, uint32_t s_id, uint32_t handle, uh_cb_evt_t const *evt);

/**
 * @brief   UWBS instance structure expose to bus manager
 */
struct _uwbs {
    uwbs_cb_t   cb;             /*!< General evts calback */
    uint32_t    bid;            /*!< bus id */
    uint32_t    uid;            /*!< uwbs id */
};

#ifdef __cplusplus
}
#endif

#endif // _UCI_HOST_DEFS_H_

/** @} */
