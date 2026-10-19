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
 * @defgroup uci_types Types
 * @brief   The data types defined by UCI Spec
 * @{
 * @ingroup uci_host
 * @{
 * @file    uci_types.h
 * @brief   Impl the data types defined by UCI Spec
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 */

#ifndef _UCI_TYPES_H_
#define _UCI_TYPES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "types_common.h"
#include "types_core.h"
#include "types_sess_ctrl.h"
#include "types_sess_cfg.h"
#include "types_vend.h"
#include "types_data_msg.h"

/**
 * @brief   The content of UCI APIs asynchronous or Responses callback
 */
typedef union {
    uci_dev_info_t              dev_info;       /*!< @ref uci_core_get_dev_info */
    uci_dev_caps_t              caps_info;      /*!< @ref uci_core_get_caps_info */
    uci_uwbs_ts_t               uwbs_ts;        /*!< @ref uci_core_query_ts */
    uci_get_params_t            get_params;     /*!< @ref uci_core_get_cfg or @ref uci_sess_get_app_cfg */
    uci_set_params_t            set_params;     /*!< @ref uci_core_set_cfg or @ref uci_sess_set_app_cfg */
    uci_sess_init_t             sess_init;      /*!< @ref uci_sess_init */
    uci_sess_state_t            sess_stat;      /*!< @ref uci_sess_get_state */
    uci_sess_count_t            sess_count;     /*!< @ref uci_sess_get_count */
    uci_sess_rng_cnt_t          rng_cnt;        /*!< @ref uci_sess_get_rng_count */
    uci_sess_mcast_t            mcast;          /*!< @ref uci_sess_upd_cntrlr_mcast_list */
    uci_sess_dt_anch_rr_t       dt_anch_rr;     /*!< @ref uci_sess_upd_dt_anch_rrs */
    uci_sess_dt_tag_rr_t        dt_tag_rr;      /*!< @ref uci_sess_upd_dt_tag_rrs */
    uci_sess_q_rng_dsize_t      rng_dsize;      /*!< @ref uci_sess_q_dsize_in_rng */
    uci_sess_crt_ll_t           crt_ll;         /*!< @ref uci_sess_crt_ll */
    uci_sess_ll_param_t         ll_param;       /*!< @ref uci_sess_get_ll_param */
    uci_vend_set_data_t         vend_set;       /*!< @ref uci_vend_set_user_data */
    uci_vend_bl_ver_t           bl_ver;         /*!< @ref uci_vend_get_bl_ver */
    uci_vend_app_ver_t          app_ver;        /*!< @ref uci_vend_get_bl_ver */
    uci_vend_nvm_t              nvm;            /*!< @ref uci_vend_read_nvm */
} uci_uwbs_resp_t;

/**
 * @brief   UWBS Notification structure
 */
typedef union {
    uci_dev_stat_ntf_t          dev_stat;       /*!< UWBS Status Change Notification */
    uci_ger_err_ntf_t           ger_err;        /*!< Generic error with UWBS */
    uci_sess_stat_ntf_t         sess_stat;      /*!< Session state change notification */
    uci_sess_mcast_ntf_t        mcast;          /*!< Multicast update result notification */
    uci_sess_dtpcm_ntf_t        dtpcm_cfg;      /*!< DTPCM configuration result notification */
    uci_sess_info_ntf_t         sess_info;      /*!< Ranging result notification */
    uci_sess_dcredit_ntf_t      data_credit;    /*!< Session data credit */
    uci_sess_dxfer_stat_ntf_t   dxfer_stat;     /*!< Session data transfer status */
    uci_sess_role_chg_ntf_t     role_chg;       /*!< Role change event */
    uci_sess_crt_ll_ntf_t       crt_ll;         /*!< Logical Link creation result */
    uci_sess_ll_uwbs_cls_ntf_t  ll_uwbs_cls;    /*!< Logical Link UWBS closed */
    uci_sess_ll_uwbs_crt_ntf_t  ll_uwbs_crt;    /*!< Logical Link UWBS creation */
    uci_vend_user_data_ntf_t    user_data;      /*!< Data received from peer device */
    uci_vend_radar_rdata_ntf_t  radar_rdata;    /*!< Radar raw data */
    uci_vend_debug_csi_ntf_t    debug_csi;      /*!< Debug CSI data */
} uci_uwbs_ntf_t;

/**
 * @brief   Data message from peer UWBS
 */
typedef union {
    uci_byp_dmsg_t      byp_dmsg;       /*!< Bypass Data message */
    uci_ll_dmsg_t       ll_dmsg;        /*!< CL/CO data message */
} uci_uwbs_dmsg_t;

#ifdef __cplusplus
}
#endif

#endif // _UCI_TYPES_H_

/** @} */
/** @} */
