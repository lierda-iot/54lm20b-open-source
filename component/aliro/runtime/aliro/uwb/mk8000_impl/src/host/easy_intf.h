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
 * @mainpage UCI Host - V3.x or above
 *
 * @brief The library used to interact with UWBS and save your days hopefully
 *
 * @important  This UCI Host library has the following features
 *          - Works asynchronously, caches relevant opreations/requests after APIs gets called, and then gets all jobs done inside @ref uh_easy_loop
 *          - When the UCI Message or any segmentation has been sent, the platform needs to call @ref uh_plat_send_cmplt and @ref uh_easy_loop
 *          - When received Responses, Notifications or any Message segmentations, the platform needs to call @ref uh_plat_submit_pkt and @ref uh_easy_loop \n
 *              If received data being parsed successful, the upper layer will be notified through callback @ref uwbs_t::cb
 *          - The platform needs to ensure that while the @ref uh_plat_submit_pkt gets called, the provided buffer must remain unchanged  \n
 *              otherwise the UCI Host may consider the data is corrupted and discard it
 *          - Support creating multiple buses, each bus allows to mount multiple UWBS instances, the number depends on the memory provided by the platform
 *          - Has the ability to process multiple consecutively arriving data. The number of caches is specified when creating UWBS, refer to @ref uh_create_uwbs
 *          - UCI Messages belongs to different buses can be processed in concurrence
 *          - UCI Messages on the same bus are processed in the order they were committed  \n
 *              and subsequent Messages can only be handled after the current Command got processed (responsed or timeout)
 *          - Drop all UCI Messages in the queue which belongs to a specified UWBS instance when response timeout occurs
 *          - To make UCI Host work correctly, you need to implement some platform-related functions, take a look at @ref uh_port.h and @ref uh_cfg.h
 *          - The stack consumed of the APIs in @ref easy_intf.h and @ref raw_intf.h is not less than @ref UCI_BUILD_MAX_STACK_BUF
 *          - Please note that while @ref uwbs_t::cb gets called from @ref uh_easy_loop    \n
 *              the maximum stack depth is not less than @ref UH_MAX_PARSE_DUMP_BUF pluses the stack consumed by the callback
 * @important   The typical steps to start session
 *          - Adjust @ref UH_RESP_GUARD_TIMEOUT and give a reasonable response timeout
 *          - Adjust @ref UH_REASM_GUARD_TIMEOUT and give a reasonable segmentation reassemble timeout
 *          - @ref uh_create_uwbs create as many UWBS as you need and assign each one of them a unique [bus id + uwbs id] combination
 *          - @ref uh_assign_reasm_buf assign reassembly segmentations buffer to save long packets   \n
 *                  No need to call this API if you are sure you will never receive any messages in segmentations
 *          - @ref uh_core_dev_reset stop/deinit all sessions and reset internal status of UWBS instance if needed
 *          - Choose the right session type according to your need and do some pre-configuration   \n
 *                  such as @ref uh_set_tsched_params_to_def
 *          - Create and initialize the sessions for all UWBS instances just created    \n
 *                  such as @ref uh_sess_tsched_init
 *          - @ref uh_sess_start start session
 *          - @ref uh_sess_stop stop session when no more ranging is needed and saving power too
 *          - @ref uh_sess_deinit stop and reclaim session resources
 *          - @ref uh_vend_enter_shelf_mode to save more power than @ref uh_sess_stop, but it will need external signal as well as way more time to wakeup
 *          - @ref uh_easy_loop kick UCI Host when times up or @ref uh_sched_me tells you
 *          - The upper layer shall handle every event which @ref uwbs_cb_t or @ref sess_cb_t forwards them
 * @note    Read relevant chapters of UWB COMMAND INTERFACE SPECIFICATION to help understand the APIs and parameters provided by this UCI Host
 * @note    You can configure the resources consumption and features for this UCI Host library over @ref uh_cfg.h
 */

/**
 * @defgroup uci_host UCI Host
 * @brief   This library runs on the FiRa UCI Host side and provides interfaces for controlling and receiving data from UWBS
 */

/**
 * @defgroup uh_intf Upper layer interfaces
 * @brief   Provides high-level APIs to interact with UWBS
 * @{
 * @ingroup uci_host
 * @{
 * @file    easy_intf.h
 * @brief   Provides high-level APIs to interact with UWBS
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 */

#ifndef _UCI_HOST_EASY_INTF_H_
#define _UCI_HOST_EASY_INTF_H_

#include "uci_pack.h"
#include "raw_intf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UCI_HOST_VER_STR    "v4.0.0_r2"    /*!< Version string */

/**
 * @brief   time-scheduled TWR params set
 */
typedef struct {
    uci_sess_type_e         sess_type;          /*!< @ref uci_sess_type_e */
    uci_dev_type_e          dev_type;           /*!< @ref UCI_APP_DEVICE_TYPE */
    uci_dev_role_e          dev_role;           /*!< @ref UCI_APP_DEVICE_ROLE */
    uint8_t const           (*dev_mac)[2];      /*!< @ref UCI_APP_DEVICE_MAC_ADDRESS */
    uint8_t                 no_of_cntrlee;      /*!< @ref UCI_APP_NUMBER_OF_CONTROLEES */
    uint8_t                 (*dst_mac)[2];      /*!< @ref UCI_APP_DST_MAC_ADDRESS */
    uint8_t                 priority;           /*!< @ref UCI_APP_SESSION_PRIORITY */
    uci_ops_sw_e            key_rot;            /*!< @ref UCI_APP_KEY_ROTATION */
    uint8_t                 key_rot_rate;       /*!< @ref UCI_APP_KEY_ROTATION_RATE */
    uint8_t const           (*vend_id)[2];      /*!< @ref UCI_APP_VENDOR_ID */
    uint8_t const           (*sts_iv)[6];       /*!< @ref UCI_APP_STATIC_STS_IV */
    uci_rr_usage_e          rr_usage;           /*!< @ref UCI_APP_RANGING_ROUND_USAGE */
    uci_hop_mode_e          hop_mode;           /*!< @ref UCI_APP_HOPPING_MODE */
    uci_sts_cfg_e           sts_cfg;            /*!< @ref UCI_APP_STS_CONFIG */
    uci_ll_mode_e           llm;                /*!< @ref UCI_APP_LINK_LAYER_MODE */
    uint8_t                 rr_ctrl;            /*!< @ref UCI_APP_RANGING_ROUND_CONTROL */
    uint8_t                 block_stride;       /*!< @ref UCI_APP_BLOCK_STRIDE_LENGTH */
    uint8_t                 inband_term_cnt;    /*!< @ref UCI_APP_IN_BAND_TERMINATION_ATTEMPT_COUNT */
    uint16_t                slot_dur;           /*!< @ref UCI_APP_SLOT_DURATION */
    uint32_t                rng_dur;            /*!< @ref UCI_APP_RANGING_DURATION */
    uint8_t                 slots_per_rr;       /*!< @ref UCI_APP_SLOTS_PER_RR */
    uint16_t                max_rr_retry;       /*!< @ref UCI_APP_MAX_RR_RETRY */
    uint16_t                max_meas;           /*!< @ref UCI_APP_MAX_NUMBER_OF_MEASUREMENTS */
    uint8_t                 ruselt_rpt;         /*!< @ref UCI_APP_RESULT_REPORT_CONFIG */
    uci_sess_info_ntf_cfg_e sess_info_ntf;      /*!< @ref UCI_APP_SESSION_INFO_NTF_CONFIG */
    uci_ops_sw_e            rssi_rptg;          /*!< @ref UCI_APP_RSSI_REPORTING */
    uci_aoa_req_e           aoa_req;            /*!< @ref UCI_APP_AOA_RESULT_REQ */
    float                   az_lower;           /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    float                   az_upper;           /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    float                   elev_lower;         /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    float                   elev_upper;         /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    uint16_t                near_prox;          /*!< @ref UCI_APP_NEAR_PROXIMITY_CONFIG */
    uint16_t                far_prox;           /*!< @ref UCI_APP_FAR_PROXIMITY_CONFIG */
    uint32_t                sub_sess_id;        /*!< @ref UCI_APP_SUB_SESSION_ID */
    uint8_t                 sess_key_len;       /*!< @ref UCI_APP_SUB_SESSION_KEY and @ref UCI_APP_SESSION_KEY */
    uint8_t const           *sess_key;          /*!< @ref UCI_APP_SESSION_KEY */
    uint8_t const           *sub_sess_key;      /*!< @ref UCI_APP_SUB_SESSION_KEY */
    uci_sess_data_endp_e    data_endp;          /*!< @ref UCI_APP_APPLICATION_DATA_ENDPOINT */
    uci_channel_e           channel;            /*!< @ref UCI_APP_CHANNEL_NUMBER */
    uci_prf_mode_e          prf;                /*!< @ref UCI_APP_PRF_MODE */
    uci_rframe_type_e       rframe;             /*!< @ref UCI_APP_RFRAME_CONFIG */
    uci_pa_ci_e             ci;                 /*!< @ref UCI_APP_PREAMBLE_CODE_INDEX */
    uci_pa_dur_e            pa_dur;             /*!< @ref UCI_APP_PREAMBLE_DURATION */
    uci_sfd_id_e            sfd;                /*!< @ref UCI_APP_SFD_ID */
    uci_sts_segs_e          sts_segs;           /*!< @ref UCI_APP_NUMBER_OF_STS_SEGMENTS */
    uci_sts_length_e        sts_len;            /*!< @ref UCI_APP_STS_LENGTH */
    uci_bprf_phr_dr_e       phr_dr;             /*!< @ref UCI_APP_BPRF_PHR_DATA_RATE */
    uci_psdu_dr_e           psdu_dr;            /*!< @ref UCI_APP_PSDU_DATA_RATE */
    uci_fcs_type_e          fcs_type;           /*!< @ref UCI_APP_MAC_FCS_TYPE */
} uh_tsched_params_t;

/**
 * @brief   OWR AoA params set
 */
typedef struct {
    uci_sess_type_e         sess_type;          /*!< @ref uci_sess_type_e */
    uci_dev_role_e          dev_role;           /*!< @ref UCI_APP_DEVICE_ROLE */
    uci_mac_addr_mode_e     mac_mode;			/*!< @ref UCI_APP_MAC_ADDRESS_MODE */
    uint8_t const           *dev_mac;			/*!< @ref UCI_APP_DEVICE_MAC_ADDRESS */
    uint8_t const           (*vend_id)[2];      /*!< @ref UCI_APP_VENDOR_ID */
    uint8_t const           (*sts_iv)[6];       /*!< @ref UCI_APP_STATIC_STS_IV */
    uint8_t                 priority;           /*!< @ref UCI_APP_SESSION_PRIORITY */
    uint32_t                rng_dur;            /*!< @ref UCI_APP_RANGING_DURATION */
    uint16_t                max_rr_retry;       /*!< @ref UCI_APP_MAX_RR_RETRY */
    uint8_t                 min_frames_per_rr;	/*!< @ref UCI_APP_MIN_FRAMES_PER_RR */
    uint8_t                 inter_frame_intvl;	/*!< @ref UCI_APP_INTER_FRAME_INTERVAL */
    uint8_t                 rept;				/*!< @ref UCI_APP_DATA_REPETITION_COUNT */
    uint16_t                mtu_size;			/*!< @ref UCI_APP_MTU_SIZE */
    uint16_t                max_meas;           /*!< @ref UCI_APP_MAX_NUMBER_OF_MEASUREMENTS */
    uci_sess_info_ntf_cfg_e sess_info_ntf;      /*!< @ref UCI_APP_SESSION_INFO_NTF_CONFIG */
    uci_ops_sw_e            dxfer_stat_ntf;		/*!< @ref UCI_APP_SESSION_DATA_TRANSFER_STATUS_NTF_CONFIG */
    uci_aoa_meas_ntf_prd_e  meas_ntf_period;	/*!< @ref UCI_APP_OWR_AOA_MEASUREMENT_NTF_PERIOD */
    uci_sess_data_endp_e    data_endp;          /*!< @ref UCI_APP_APPLICATION_DATA_ENDPOINT */
    uci_channel_e           channel;            /*!< @ref UCI_APP_CHANNEL_NUMBER */
    uci_prf_mode_e          prf;                /*!< @ref UCI_APP_PRF_MODE */
    uci_pa_ci_e             ci;                 /*!< @ref UCI_APP_PREAMBLE_CODE_INDEX */
    uci_pa_dur_e            pa_dur;             /*!< @ref UCI_APP_PREAMBLE_DURATION */
    uci_sfd_id_e            sfd;                /*!< @ref UCI_APP_SFD_ID */
    uci_bprf_phr_dr_e       phr_dr;             /*!< @ref UCI_APP_BPRF_PHR_DATA_RATE */
    uci_psdu_dr_e           psdu_dr;            /*!< @ref UCI_APP_PSDU_DATA_RATE */
    uci_sts_segs_e          sts_segs;           /*!< @ref UCI_APP_NUMBER_OF_STS_SEGMENTS */
    uci_sts_length_e        sts_len;            /*!< @ref UCI_APP_STS_LENGTH */
    uci_fcs_type_e          fcs_type;           /*!< @ref UCI_APP_MAC_FCS_TYPE */
} uh_aoa_params_t;

/**
 * @brief   Contention-based TWR params set
 */
typedef struct {
    uci_sess_type_e         sess_type;          /*!< @ref uci_sess_type_e */
    uci_dev_type_e          dev_type;           /*!< @ref UCI_APP_DEVICE_TYPE */
    uci_dev_role_e          dev_role;           /*!< @ref UCI_APP_DEVICE_ROLE */
    uint8_t const           (*dev_mac)[2];      /*!< @ref UCI_APP_DEVICE_MAC_ADDRESS */
    uint8_t                 priority;           /*!< @ref UCI_APP_SESSION_PRIORITY */
    uint8_t const           (*vend_id)[2];      /*!< @ref UCI_APP_VENDOR_ID */
    uint8_t const           (*sts_iv)[6];       /*!< @ref UCI_APP_STATIC_STS_IV */
    uci_rr_usage_e          rr_usage;           /*!< @ref UCI_APP_RANGING_ROUND_USAGE */
    uci_hop_mode_e          hop_mode;           /*!< @ref UCI_APP_HOPPING_MODE */
    uci_ll_mode_e           llm;                /*!< @ref UCI_APP_LINK_LAYER_MODE */
    uint8_t                 rr_ctrl;            /*!< @ref UCI_APP_RANGING_ROUND_CONTROL */
    uint8_t                 block_stride;       /*!< @ref UCI_APP_BLOCK_STRIDE_LENGTH */
    uint8_t                 inband_term_cnt;    /*!< @ref UCI_APP_IN_BAND_TERMINATION_ATTEMPT_COUNT */
    uint16_t                slot_dur;           /*!< @ref UCI_APP_SLOT_DURATION */
    uint32_t                rng_dur;            /*!< @ref UCI_APP_RANGING_DURATION */
    uint8_t                 slots_per_rr;       /*!< @ref UCI_APP_SLOTS_PER_RR */
    uint16_t                max_rr_retry;       /*!< @ref UCI_APP_MAX_RR_RETRY */
    uint16_t                max_meas;           /*!< @ref UCI_APP_MAX_NUMBER_OF_MEASUREMENTS */
    uint8_t                 ruselt_rpt;         /*!< @ref UCI_APP_RESULT_REPORT_CONFIG */
    uci_sess_info_ntf_cfg_e sess_info_ntf;      /*!< @ref UCI_APP_SESSION_INFO_NTF_CONFIG */
    uci_ops_sw_e            rssi_rptg;          /*!< @ref UCI_APP_RSSI_REPORTING */
    uci_aoa_req_e           aoa_req;            /*!< @ref UCI_APP_AOA_RESULT_REQ */
    float                   az_lower;           /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    float                   az_upper;           /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    float                   elev_lower;         /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    float                   elev_upper;         /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    uint16_t                near_prox;          /*!< @ref UCI_APP_NEAR_PROXIMITY_CONFIG */
    uint16_t                far_prox;           /*!< @ref UCI_APP_FAR_PROXIMITY_CONFIG */
    uint8_t                 cap_max;			/*!< @ref UCI_APP_CAP_SIZE_RANGE */
    uint8_t                 cap_min;			/*!< @ref UCI_APP_CAP_SIZE_RANGE */
    uint8_t                 jit_win;			/*!< @ref UCI_APP_TX_JITTER_WINDOW_SIZE */
    uci_sess_data_endp_e    data_endp;          /*!< @ref UCI_APP_APPLICATION_DATA_ENDPOINT */
    uci_channel_e           channel;            /*!< @ref UCI_APP_CHANNEL_NUMBER */
    uci_prf_mode_e          prf;                /*!< @ref UCI_APP_PRF_MODE */
    uci_pa_ci_e             ci;                 /*!< @ref UCI_APP_PREAMBLE_CODE_INDEX */
    uci_pa_dur_e            pa_dur;             /*!< @ref UCI_APP_PREAMBLE_DURATION */
    uci_sfd_id_e            sfd;                /*!< @ref UCI_APP_SFD_ID */
    uci_sts_segs_e          sts_segs;           /*!< @ref UCI_APP_NUMBER_OF_STS_SEGMENTS */
    uci_sts_length_e        sts_len;            /*!< @ref UCI_APP_STS_LENGTH */
    uci_bprf_phr_dr_e       phr_dr;             /*!< @ref UCI_APP_BPRF_PHR_DATA_RATE */
    uci_psdu_dr_e           psdu_dr;            /*!< @ref UCI_APP_PSDU_DATA_RATE */
    uci_fcs_type_e          fcs_type;           /*!< @ref UCI_APP_MAC_FCS_TYPE */
} uh_cbased_params_t;

/**
 * @brief   DL-TDoA params set
 */
typedef struct {
    uci_sess_type_e         sess_type;          /*!< @ref uci_sess_type_e */
    uci_dev_role_e          dev_role;           /*!< @ref UCI_APP_DEVICE_ROLE */
    uci_mac_addr_mode_e     mac_mode;			/*!< @ref UCI_APP_MAC_ADDRESS_MODE */
    uint8_t const           *dev_mac;			/*!< @ref UCI_APP_DEVICE_MAC_ADDRESS */
    uci_dt_rng_meth_e       meth;				/*!< @ref UCI_APP_DL_TDOA_RANGING_METHOD */
    uint8_t                 priority;           /*!< @ref UCI_APP_SESSION_PRIORITY */
    uint8_t const           (*vend_id)[2];      /*!< @ref UCI_APP_VENDOR_ID */
    uint8_t const           (*sts_iv)[6];       /*!< @ref UCI_APP_STATIC_STS_IV */
    uint8_t                 rrs_per_block;		/*!< @ref UCI_APP_DL_TDOA_RRS_PER_BLOCK */
    uint8_t                 skip_blocks;		/*!< @ref UCI_APP_DL_TDOA_BLOCK_SKIPPING */
    uci_ops_sw_e            hop_count;			/*!< @ref UCI_APP_DL_TDOA_HOP_COUNT */
    uint8_t                 rept;				/*!< @ref UCI_APP_DATA_REPETITION_COUNT */
    uint8_t                 tx_ts_cfg;			/*!< @ref UCI_APP_DL_TDOA_TX_TIMESTAMP_CONF */
    uci_ops_sw_e            anch_cfo;			/*!< @ref UCI_APP_DL_TDOA_ANCHOR_CFO */
    uci_ops_sw_e            tx_active_rrs;		/*!< @ref UCI_APP_DL_TDOA_TX_ACTIVE_RANGING_ROUNDS */
    uci_ops_sw_e            resp_tof;			/*!< @ref UCI_APP_DL_TDOA_RESPONDER_TOF */
    uci_dt_anch_loca_v1_t   *loca_v1;			/*!< @ref UCI_APP_DL_TDOA_ANCHOR_LOCATION */
    uci_dt_anch_loca_v2_t   *loca_v2;			/*!< @ref UCI_APP_DL_TDOA_ANCHOR_LOCATION_V2 */
    uci_dt_meas_ntf_v_e     ntf_ver;			/*!< @ref UCI_APP_DL_TDOA_MEASUREMENT_NTF_V2 */
    uint8_t                 supercluster_id;	/*!< @ref UCI_APP_DL_TDOA_SUPERCLUSTER_ID */
    uci_rr_usage_e          rr_usage;           /*!< @ref UCI_APP_RANGING_ROUND_USAGE */
    uint16_t                slot_dur;           /*!< @ref UCI_APP_SLOT_DURATION */
    uint32_t                rng_dur;            /*!< @ref UCI_APP_RANGING_DURATION */
    uint8_t                 slots_per_rr;       /*!< @ref UCI_APP_SLOTS_PER_RR */
    uint16_t                max_rr_retry;       /*!< @ref UCI_APP_MAX_RR_RETRY */
    uint16_t                max_meas;           /*!< @ref UCI_APP_MAX_NUMBER_OF_MEASUREMENTS */
    uci_sess_info_ntf_cfg_e sess_info_ntf;      /*!< @ref UCI_APP_SESSION_INFO_NTF_CONFIG */
    uci_ops_sw_e            rssi_rptg;          /*!< @ref UCI_APP_RSSI_REPORTING */
    uci_aoa_req_e           aoa_req;            /*!< @ref UCI_APP_AOA_RESULT_REQ */
    float                   az_lower;           /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    float                   az_upper;           /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    float                   elev_lower;         /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    float                   elev_upper;         /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    uci_ops_sw_e            dxfer_stat_ntf;		/*!< @ref UCI_APP_SESSION_DATA_TRANSFER_STATUS_NTF_CONFIG */
    uci_sess_data_endp_e    data_endp;          /*!< @ref UCI_APP_APPLICATION_DATA_ENDPOINT */
    uci_channel_e           channel;            /*!< @ref UCI_APP_CHANNEL_NUMBER */
    uci_prf_mode_e          prf;                /*!< @ref UCI_APP_PRF_MODE */
    uci_pa_ci_e             ci;                 /*!< @ref UCI_APP_PREAMBLE_CODE_INDEX */
    uci_pa_dur_e            pa_dur;             /*!< @ref UCI_APP_PREAMBLE_DURATION */
    uci_sfd_id_e            sfd;                /*!< @ref UCI_APP_SFD_ID */
    uci_bprf_phr_dr_e       phr_dr;             /*!< @ref UCI_APP_BPRF_PHR_DATA_RATE */
    uci_psdu_dr_e           psdu_dr;            /*!< @ref UCI_APP_PSDU_DATA_RATE */
    uci_sts_segs_e          sts_segs;           /*!< @ref UCI_APP_NUMBER_OF_STS_SEGMENTS */
    uci_sts_length_e        sts_len;            /*!< @ref UCI_APP_STS_LENGTH */
    uci_fcs_type_e          fcs_type;           /*!< @ref UCI_APP_MAC_FCS_TYPE */
} uh_dt_params_t;

/**
 * @brief   UL-TDoA params set
 */
typedef struct {
    uci_sess_type_e         sess_type;          /*!< @ref uci_sess_type_e */
    uci_dev_role_e          dev_role;           /*!< @ref UCI_APP_DEVICE_ROLE */
    uci_mac_addr_mode_e     mac_mode;			/*!< @ref UCI_APP_MAC_ADDRESS_MODE */
    uint8_t const           *dev_mac;			/*!< @ref UCI_APP_DEVICE_MAC_ADDRESS */
    uci_ut_dev_id_len_e     dev_id_len;			/*!< @ref UCI_APP_UL_TDOA_DEVICE_ID */
    uint8_t const           (*dev_id)[8];		/*!< @ref UCI_APP_UL_TDOA_DEVICE_ID */
    uint8_t                 priority;           /*!< @ref UCI_APP_SESSION_PRIORITY */
    uint8_t const           (*vend_id)[2];      /*!< @ref UCI_APP_VENDOR_ID */
    uint8_t const           (*sts_iv)[6];       /*!< @ref UCI_APP_STATIC_STS_IV */
    uint8_t                 rept;				/*!< @ref UCI_APP_DATA_REPETITION_COUNT */
    uint16_t                max_rr_retry;       /*!< @ref UCI_APP_MAX_RR_RETRY */
    uci_aoa_req_e           aoa_req;            /*!< @ref UCI_APP_AOA_RESULT_REQ */
    float                   az_lower;           /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    float                   az_upper;           /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    float                   elev_lower;         /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    float                   elev_upper;         /*!< @ref UCI_APP_AOA_BOUND_CONFIG */
    uint32_t                tx_intvl;			/*!< @ref UCI_APP_UL_TDOA_TX_INTERVAL */
    uint32_t                rand_win;			/*!< @ref UCI_APP_UL_TDOA_RANDOM_WINDOW */
    uint8_t                 ntf_intvl;			/*!< @ref UCI_APP_UL_TDOA_NTF_REPORT_CONFIG */
    uint8_t                 ntf_blinks;			/*!< @ref UCI_APP_UL_TDOA_NTF_REPORT_CONFIG */
    uint8_t                 ntf_evts;			/*!< @ref UCI_APP_UL_TDOA_NTF_REPORT_CONFIG */
    uci_ut_tx_ts_e          tx_ts;				/*!< @ref UCI_APP_UL_TDOA_TX_TIMESTAMP */
    uci_ops_sw_e            dxfer_stat_ntf;		/*!< @ref UCI_APP_SESSION_DATA_TRANSFER_STATUS_NTF_CONFIG */
    uci_sess_data_endp_e    data_endp;          /*!< @ref UCI_APP_APPLICATION_DATA_ENDPOINT */
    uci_channel_e           channel;            /*!< @ref UCI_APP_CHANNEL_NUMBER */
    uci_prf_mode_e          prf;                /*!< @ref UCI_APP_PRF_MODE */
    uci_pa_ci_e             ci;                 /*!< @ref UCI_APP_PREAMBLE_CODE_INDEX */
    uci_pa_dur_e            pa_dur;             /*!< @ref UCI_APP_PREAMBLE_DURATION */
    uci_sfd_id_e            sfd;                /*!< @ref UCI_APP_SFD_ID */
    uci_bprf_phr_dr_e       phr_dr;             /*!< @ref UCI_APP_BPRF_PHR_DATA_RATE */
    uci_psdu_dr_e           psdu_dr;            /*!< @ref UCI_APP_PSDU_DATA_RATE */
    uci_sts_segs_e          sts_segs;           /*!< @ref UCI_APP_NUMBER_OF_STS_SEGMENTS */
    uci_sts_length_e        sts_len;            /*!< @ref UCI_APP_STS_LENGTH */
    uci_fcs_type_e          fcs_type;           /*!< @ref UCI_APP_MAC_FCS_TYPE */
} uh_ut_params_t;

/**
 * @brief   Hybrid UWB Scheduling params set
 */
typedef struct {
    uci_dev_type_e          dev_type;           /*!< @ref UCI_APP_DEVICE_TYPE */
    uci_dev_role_e          dev_role;           /*!< @ref UCI_APP_DEVICE_ROLE */
    uci_mac_addr_mode_e     mac_mode;			/*!< @ref UCI_APP_MAC_ADDRESS_MODE */
    uint8_t const           *dev_mac;			/*!< @ref UCI_APP_DEVICE_MAC_ADDRESS */
    uint8_t                 priority;           /*!< @ref UCI_APP_SESSION_PRIORITY */
    uci_hop_mode_e          hop_mode;           /*!< @ref UCI_APP_HOPPING_MODE */
    uint8_t                 block_stride;       /*!< @ref UCI_APP_BLOCK_STRIDE_LENGTH */
    uint8_t                 inband_term_cnt;    /*!< @ref UCI_APP_IN_BAND_TERMINATION_ATTEMPT_COUNT */
    uint16_t                slot_dur;           /*!< @ref UCI_APP_SLOT_DURATION */
    uint32_t                rng_dur;            /*!< @ref UCI_APP_RANGING_DURATION */
    uint8_t                 slots_per_rr;       /*!< @ref UCI_APP_SLOTS_PER_RR */
    uint16_t                max_rr_retry;       /*!< @ref UCI_APP_MAX_RR_RETRY */
    uint16_t                max_meas;           /*!< @ref UCI_APP_MAX_NUMBER_OF_MEASUREMENTS */
    uci_channel_e           channel;            /*!< @ref UCI_APP_CHANNEL_NUMBER */
    uci_prf_mode_e          prf;                /*!< @ref UCI_APP_PRF_MODE */
    uci_pa_ci_e             ci;                 /*!< @ref UCI_APP_PREAMBLE_CODE_INDEX */
    uci_pa_dur_e            pa_dur;             /*!< @ref UCI_APP_PREAMBLE_DURATION */
    uci_sfd_id_e            sfd;                /*!< @ref UCI_APP_SFD_ID */
    uci_bprf_phr_dr_e       phr_dr;             /*!< @ref UCI_APP_BPRF_PHR_DATA_RATE */
    uci_psdu_dr_e           psdu_dr;            /*!< @ref UCI_APP_PSDU_DATA_RATE */
    uci_fcs_type_e          fcs_type;           /*!< @ref UCI_APP_MAC_FCS_TYPE */
} uh_hus_params_t;

/**
 * @brief   Data-Transfer params set
 */
typedef struct {
    uci_sess_type_e         sess_type;          /*!< @ref uci_sess_type_e */
    uci_dev_type_e          dev_type;           /*!< @ref UCI_APP_DEVICE_TYPE */
    uci_dev_role_e          dev_role;           /*!< @ref UCI_APP_DEVICE_ROLE */
    uci_mac_addr_mode_e     mac_mode;			/*!< @ref UCI_APP_MAC_ADDRESS_MODE */
    uint8_t const           *dev_mac;			/*!< @ref UCI_APP_DEVICE_MAC_ADDRESS */
    uint8_t                 priority;           /*!< @ref UCI_APP_SESSION_PRIORITY */
    uci_ops_sw_e            key_rot;            /*!< @ref UCI_APP_KEY_ROTATION */
    uint8_t                 key_rot_rate;       /*!< @ref UCI_APP_KEY_ROTATION_RATE */
    uint8_t const           (*vend_id)[2];      /*!< @ref UCI_APP_VENDOR_ID */
    uint8_t const           (*sts_iv)[6];       /*!< @ref UCI_APP_STATIC_STS_IV */
    uci_sts_cfg_e           sts_cfg;            /*!< @ref UCI_APP_STS_CONFIG */
    uci_ll_mode_e           llm;                /*!< @ref UCI_APP_LINK_LAYER_MODE */
    uint8_t                 inband_term_cnt;    /*!< @ref UCI_APP_IN_BAND_TERMINATION_ATTEMPT_COUNT */
    uint16_t                slot_dur;           /*!< @ref UCI_APP_SLOT_DURATION */
    uint32_t                rng_dur;            /*!< @ref UCI_APP_RANGING_DURATION */
    uint16_t                max_rr_retry;       /*!< @ref UCI_APP_MAX_RR_RETRY */
    uint8_t                 sess_key_len;       /*!< @ref UCI_APP_SESSION_KEY */
    uint8_t const           *sess_key;			/*!< @ref UCI_APP_SESSION_KEY */
    uci_sess_data_endp_e    data_endp;          /*!< @ref UCI_APP_APPLICATION_DATA_ENDPOINT */
    uci_channel_e           channel;            /*!< @ref UCI_APP_CHANNEL_NUMBER */
    uci_prf_mode_e          prf;                /*!< @ref UCI_APP_PRF_MODE */
    uci_rframe_type_e       rframe;             /*!< @ref UCI_APP_RFRAME_CONFIG */
    uci_pa_ci_e             ci;                 /*!< @ref UCI_APP_PREAMBLE_CODE_INDEX */
    uci_pa_dur_e            pa_dur;             /*!< @ref UCI_APP_PREAMBLE_DURATION */
    uci_sfd_id_e            sfd;                /*!< @ref UCI_APP_SFD_ID */
    uci_bprf_phr_dr_e       phr_dr;             /*!< @ref UCI_APP_BPRF_PHR_DATA_RATE */
    uci_psdu_dr_e           psdu_dr;            /*!< @ref UCI_APP_PSDU_DATA_RATE */
    uci_sts_segs_e          sts_segs;           /*!< @ref UCI_APP_NUMBER_OF_STS_SEGMENTS */
    uci_sts_length_e        sts_len;            /*!< @ref UCI_APP_STS_LENGTH */
    uci_fcs_type_e          fcs_type;           /*!< @ref UCI_APP_MAC_FCS_TYPE */
} uh_dxfer_params_t;

/**
 * @brief   CCC ranging params set
 */
typedef struct {
    uci_dev_type_e          dev_type;           /*!< @ref UCI_APP_DEVICE_TYPE */
    uint8_t                 priority;           /*!< @ref UCI_APP_SESSION_PRIORITY */
    uint8_t                 no_of_cntrlee;      /*!< @ref UCI_APP_NUMBER_OF_CONTROLEES */
    uci_hop_mode_e          hop_mode;           /*!< @ref UCI_APP_HOPPING_MODE */
    uint32_t                hop_mode_key;		/*!< @ref UCI_APP_CCC_HOP_MODE_KEY */
    uint16_t                slot_dur;           /*!< @ref UCI_APP_SLOT_DURATION */
    uint32_t                rng_dur;            /*!< @ref UCI_APP_RANGING_DURATION */
    uint8_t                 slots_per_rr;       /*!< @ref UCI_APP_SLOTS_PER_RR */
    uint32_t                sts_idx;			/*!< @ref UCI_APP_STS_INDEX */
    uint8_t const           (*ursk)[32];	/*!< @ref UCI_APP_SESSION_KEY */
    uci_sess_info_ntf_cfg_e sess_info_ntf;      /*!< @ref UCI_APP_SESSION_INFO_NTF_CONFIG */
    uint16_t                near_prox;          /*!< @ref UCI_APP_NEAR_PROXIMITY_CONFIG */
    uint16_t                far_prox;           /*!< @ref UCI_APP_FAR_PROXIMITY_CONFIG */
    uint8_t                 resp_slot_idx;		/*!< @ref UCI_APP_CCC_RESPONDER_SLOT_INDEX */
    uint16_t                rng_proto_ver;		/*!< @ref UCI_APP_CCC_RANGING_PROTOCOL_VER */
    uci_ccc_ps_combo_e      ps_combo;			/*!< @ref UCI_APP_CCC_PULSESHAPE_COMBO */
    uint16_t                ursk_ttl;			/*!< @ref UCI_APP_CCC_URSK_TTL */
    uci_ops_sw_e            resp_part_cfg;		/*!< @ref UCI_APP_CCC_RESPONDER_PARTICIPATION_CONFIG */
    uci_channel_e           channel;            /*!< @ref UCI_APP_CHANNEL_NUMBER */
    uci_pa_ci_e             ci;                 /*!< @ref UCI_APP_PREAMBLE_CODE_INDEX */
    uint16_t                cfg_id;				/*!< @ref UCI_APP_CCC_UWB_CONFIG_ID */
} uh_ccc_params_t;

/**
 * @brief   Aliro ranging params set
 */
typedef struct {
    uci_dev_type_e          dev_type;           /*!< @ref UCI_APP_DEVICE_TYPE */
    uint8_t                 priority;           /*!< @ref UCI_APP_SESSION_PRIORITY */
    uint8_t                 no_of_cntrlee;      /*!< @ref UCI_APP_NUMBER_OF_CONTROLEES */
    uci_hop_mode_e          hop_mode;           /*!< @ref UCI_APP_HOPPING_MODE */
    uint32_t                hop_mode_key;		/*!< @ref UCI_APP_CCC_HOP_MODE_KEY */
    uint16_t                slot_dur;           /*!< @ref UCI_APP_SLOT_DURATION */
    uint32_t                rng_dur;            /*!< @ref UCI_APP_RANGING_DURATION */
    uint8_t                 slots_per_rr;       /*!< @ref UCI_APP_SLOTS_PER_RR */
    uint16_t                max_rr_retry;       /*!< @ref UCI_APP_MAX_RR_RETRY */
    uint32_t                sts_idx;			/*!< @ref UCI_APP_STS_INDEX */
    uint8_t const           (*sess_key)[32];	/*!< @ref UCI_APP_SESSION_KEY */
    uint16_t                near_prox;          /*!< @ref UCI_APP_NEAR_PROXIMITY_CONFIG */
    uint16_t                far_prox;           /*!< @ref UCI_APP_FAR_PROXIMITY_CONFIG */
    uint8_t                 resp_slot_idx;		/*!< @ref UCI_APP_CCC_RESPONDER_SLOT_INDEX */
    uint16_t                rng_proto_ver;		/*!< @ref UCI_APP_CCC_RANGING_PROTOCOL_VER */
    uint16_t                max_meas;           /*!< @ref UCI_APP_MAX_NUMBER_OF_MEASUREMENTS */
    uci_sess_info_ntf_cfg_e sess_info_ntf;      /*!< @ref UCI_APP_SESSION_INFO_NTF_CONFIG */
    uci_ccc_ps_combo_e      ps_combo;			/*!< @ref UCI_APP_CCC_PULSESHAPE_COMBO */
    uint16_t                ursk_ttl;			/*!< @ref UCI_APP_CCC_URSK_TTL */
    uint8_t                 resp_part_cfg;		/*!< @ref UCI_APP_CCC_RESPONDER_PARTICIPATION_CONFIG */
    uint8_t                 final_data2_flag;   /*!< @ref UCI_APP_ALIRO_FINAL_DATA2_FLAG */
    uint64_t                initiation_time;    /*!< @ref UCI_APP_UWB_INITIATION_TIME */
    uint8_t                 aoa_req;            /*!< @ref UCI_APP_AOA_RESULT_REQ */
    uint8_t                 mac_mode;			/*!< @ref UCI_APP_ALIRO_MAC_MODE */
    uci_channel_e           channel;            /*!< @ref UCI_APP_CHANNEL_NUMBER */
    uci_pa_ci_e             ci;                 /*!< @ref UCI_APP_PREAMBLE_CODE_INDEX */
    uint16_t                cfg_id;				/*!< @ref UCI_APP_CCC_UWB_CONFIG_ID */
} uh_aliro_params_t;

/**
 * @brief   Custom raning params set
 */
typedef struct {
    uci_dev_type_e          dev_type;           /*!< @ref UCI_APP_DEVICE_TYPE */
    uci_dev_role_e          dev_role;           /*!< @ref UCI_APP_DEVICE_ROLE */
    uint8_t const           (*dev_mac)[2];      /*!< @ref UCI_APP_DEVICE_MAC_ADDRESS */
    uint8_t                 no_of_cntrlee;      /*!< @ref UCI_APP_NUMBER_OF_CONTROLEES */
    uint8_t                 (*dst_mac)[2];      /*!< @ref UCI_APP_DST_MAC_ADDRESS */
    uint8_t                 priority;           /*!< @ref UCI_APP_SESSION_PRIORITY */
    uci_rr_usage_e          rr_usage;           /*!< @ref UCI_APP_RANGING_ROUND_USAGE */
    uint16_t                slot_dur;           /*!< @ref UCI_APP_SLOT_DURATION */
    uint32_t                rng_dur;            /*!< @ref UCI_APP_RANGING_DURATION */
    uci_aoa_req_e           aoa_req;            /*!< @ref UCI_APP_AOA_RESULT_REQ */
    uci_channel_e           channel;            /*!< @ref UCI_APP_CHANNEL_NUMBER */
    uci_prf_mode_e          prf;                /*!< @ref UCI_APP_PRF_MODE */
    uci_rframe_type_e       rframe;             /*!< @ref UCI_APP_RFRAME_CONFIG */
    uci_pa_ci_e             ci;                 /*!< @ref UCI_APP_PREAMBLE_CODE_INDEX */
    uci_pa_dur_e            pa_dur;             /*!< @ref UCI_APP_PREAMBLE_DURATION */
    uci_sfd_id_e            sfd;                /*!< @ref UCI_APP_SFD_ID */
    uci_sts_segs_e          sts_segs;           /*!< @ref UCI_APP_NUMBER_OF_STS_SEGMENTS */
    uci_sts_length_e        sts_len;            /*!< @ref UCI_APP_STS_LENGTH */
    uci_bprf_phr_dr_e       phr_dr;             /*!< @ref UCI_APP_BPRF_PHR_DATA_RATE */
    uci_psdu_dr_e           psdu_dr;            /*!< @ref UCI_APP_PSDU_DATA_RATE */
    uci_fcs_type_e          fcs_type;           /*!< @ref UCI_APP_MAC_FCS_TYPE */
} uh_cust_params_t;

/**
 * @brief   Create a UWBS instace
 * @param[in]   bid bus id
 * @param[in]   uid uwbs id
 * @param[in]   cb general evets callback
 * @return  create result
 *  @retval NULL failed to create, check    \n
 *              - whether the parameters are legal
 *              - whether the dynamic memory enough
 *  @retval !NULL created successfully
 */
uwbs_t *uh_create_uwbs(uint32_t bid, uint32_t uid, uwbs_cb_t cb);

/**
 * @brief   Reset UWBS
 * @param[in]   uwbs UWBS instance
 * @param[in]   code reset type, only 0
 * @warning You can NOT issue any command till you received \ref UH_CORE_DEV_STATUS_NTF and it's state sets to \ref DEV_STATE_READY
 * @warning All the pending commands will be discarded too
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_core_dev_reset(uwbs_t *uwbs, uint8_t code);

/**
 * @brief   Assign static buffer to reassemble UCI Message segmentations for specified UWBS
 * @param[in]   uwbs UWBS instance that needs to receive long packet
 * @param[in]   s_buff buffer to store segmentations
 * @param[in]   s_depth buffer size in bytes
 * @note    No need to call this API if you are sure the specified UWBS never sends UCI Message that exceeded 259 bytes
 *           - If you do NOT call this API, UCI Host will drop evey packet that it's PBF is not 0 \n
 *          - @p s_buff must be a static buffer and can be changed by UCI Host anytime
 *          - @p s_buff must points to a 32-bit aligned address
 *          - @p s_depth must big enough to store the maximum of UCI Message
 * @return  Return the request result, refer to @ref uh_err_codes_e
*/
int32_t uh_assign_reasm_buf(uwbs_t *uwbs, uint32_t *s_buff, uint16_t s_depth);

/**
 * @brief   Set part of fields into it's default state
 * @param[in]   params parameters
 * @warning Not each of these fields has default value
 */
void uh_set_tsched_params_to_def(uh_tsched_params_t *params);

/**
 * @brief   Set part of fields into it's default state
 * @param[in]   params parameters
 * @warning Not each of these fields has default value
 */
void uh_set_aoa_params_to_def(uh_aoa_params_t *params);

/**
 * @brief   Set part of fields into it's default state
 * @param[in]   params parameters
 * @warning Not each of these fields has default value
 */
void uh_set_cbased_params_to_def(uh_cbased_params_t *params);

/**
 * @brief   Set part of fields into it's default state
 * @param[in]   params parameters
 * @warning Not each of these fields has default value
 */
void uh_set_dt_params_to_def(uh_dt_params_t *params);

/**
 * @brief   Set part of fields into it's default state
 * @param[in]   params parameters
 * @warning Not each of these fields has default value
 */
void uh_set_ut_params_to_def(uh_ut_params_t *params);

/**
 * @brief   Set part of fields into it's default state
 * @param[in]   params parameters
 * @warning Not each of these fields has default value
 */
void uh_set_hus_params_to_def(uh_hus_params_t *params);

/**
 * @brief   Set part of fields into it's default state
 * @param[in]   params parameters
 * @warning Not each of these fields has default value
 */
void uh_set_dxfer_params_to_def(uh_dxfer_params_t *params);

/**
 * @brief   Set part of fields into it's default state
 * @param[in]   params parameters
 * @warning Not each of these fields has default value
 */
void uh_set_ccc_params_to_def(uh_ccc_params_t *params);

/**
 * @brief   Set part of fields into it's default state
 * @param[in]   params parameters
 * @warning Not each of these fields has default value
 */
void uh_set_aliro_params_to_def(uh_aliro_params_t *params);

/**
 * @brief   Set part of fields into it's default state
 * @param[in]   params parameters
 * @warning Not each of these fields has default value
 */
void uh_set_cust_params_to_def(uh_cust_params_t *params);

/**
 * @brief   Init and configure a Time-Scheduled TWR session
 * @param[in]   uwbs UWBS instace
 * @param[in]   sess session id
 * @param[in]   params parameters
 * @param[in]   cb session callback
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_tsched_init(uwbs_t *uwbs, uint32_t sess, uh_tsched_params_t *params, sess_cb_t cb);

/**
 * @brief   Init and configure a OWR for AoA measurement session
 * @param[in]   uwbs UWBS instace
 * @param[in]   sess session id
 * @param[in]   params parameters
 * @param[in]   cb session callback
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_aoa_init(uwbs_t *uwbs, uint32_t sess, uh_aoa_params_t *params, sess_cb_t cb);

/**
 * @brief   Init and configure a Contention-based TWR session
 * @param[in]   uwbs UWBS instace
 * @param[in]   sess session id
 * @param[in]   params parameters
 * @param[in]   cb session callback
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_cbased_init(uwbs_t *uwbs, uint32_t sess, uh_cbased_params_t *params, sess_cb_t cb);

/**
 * @brief   Init and configure a OWR DL-TDoA session
 * @param[in]   uwbs UWBS instace
 * @param[in]   sess session id
 * @param[in]   params parameters
 * @param[in]   cb session callback
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_dt_init(uwbs_t *uwbs, uint32_t sess, uh_dt_params_t *params, sess_cb_t cb);

/**
 * @brief   Init and configure a OWR UL-TDoA session
 * @param[in]   uwbs UWBS instace
 * @param[in]   sess session id
 * @param[in]   params parameters
 * @param[in]   cb session callback
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_ut_init(uwbs_t *uwbs, uint32_t sess, uh_ut_params_t *params, sess_cb_t cb);

/**
 * @brief   Init and configure a Hybrid UWB Scheduling session
 * @param[in]   uwbs UWBS instace
 * @param[in]   sess session id
 * @param[in]   params parameters
 * @param[in]   cb session callback
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_hus_init(uwbs_t *uwbs, uint32_t sess, uh_hus_params_t *params, sess_cb_t cb);

/**
 * @brief   Init and configure a Data Transfer mode session
 * @param[in]   uwbs UWBS instace
 * @param[in]   sess session id
 * @param[in]   params parameters
 * @param[in]   cb session callback
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_dxfer_init(uwbs_t *uwbs, uint32_t sess, uh_dxfer_params_t *params, sess_cb_t cb);

/**
 * @brief   Init and configure a CCC Raning session
 * @param[in]   uwbs UWBS instace
 * @param[in]   sess session id
 * @param[in]   params parameters
 * @param[in]   cb session callback
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_ccc_init(uwbs_t *uwbs, uint32_t sess, uh_ccc_params_t *params, sess_cb_t cb);

/**
 * @brief   Init and configure an Aliro Ranging session
 * @param[in]   uwbs UWBS instace
 * @param[in]   sess session id
 * @param[in]   params parameters
 * @param[in]   cb session callback
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_aliro_init(uwbs_t *uwbs, uint32_t sess, uh_aliro_params_t *params, sess_cb_t cb);

/**
 * @brief   Init and configure an Custom Ranging session
 * @param[in]   uwbs UWBS instace
 * @param[in]   sess session id
 * @param[in]   params parameters
 * @param[in]   cb session callback
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_cust_init(uwbs_t *uwbs, uint32_t sess, uh_cust_params_t *params, sess_cb_t cb);

/**
 * @brief   Create Logical Link with sdu for a specified handle
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle the session handle to be queried
 * @param[in]   sel link layer mode selector
 * @param[in]   dest 8 bytes logical destination address
 * @param[in]   msdu_set true to set Maximum transmit and receive SDU Size, otherwise ignore
 * @param[in]   tx max sdu size for tx
 * @param[in]   rx max sdu size for rx
 * @note    If in short address mode then each bytes from 2-7 of @p dest shall be set to zero
 * @note    Operation results is descripted by @ref uci_sess_crt_ll_t
 * @warning Please note the following limitations
 *          - Controller only
 *          - If Session Type is set to 0x02 or 0x04, then no restrictions are defined for the parameters
 *          - If Session Type is set to 0x01 or 0x05, then Link Layer Mode Selector shall either be set to 0x00, 0x01, or 0x04
 *          - If CO mode is used, then the Host shall not set the Destination Address Field to broadcast (i.e., first two Bytes or all Bytes each set to 0xFF)
 *          - Prior to issuing the LOGICAL_LINK_CREATE_CMD, the Host can retrieve the UWBS maximum transmit and receive SDU using the LOGICAL_LINK_GET_PARAM_CMD
 *          - It is recommended that the Host adds the MAX SDU SIZE field in the LOGICAL_LINK_CREATE_CMD only for the first CL link created for the same remote device in a session
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_crt_ll(uwbs_t *uwbs, uint32_t handle, uci_llm_sel_e sel, uint8_t const dest[8],
    bool msdu_set, uci_max_sdu_e tx, uci_max_sdu_e rx);

/**
 * @brief   Close Logical Link for a specified handle
 * @param[in]   uwbs UWBS instance
 * @param[in]   conn_id the logical link to be queried
 * @warning LOGICAL_LINK_CREATE_CMD is applicable to Controller only
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_cls_ll(uwbs_t *uwbs, uint32_t conn_id);

/**
 * @brief   Get parameters of Logical Link for a specified handle
 * @param[in]   uwbs UWBS instance
 * @param[in]   conn_id the logical link to be queried
 * @note    Operation results is descripted by @ref uci_sess_ll_param_t
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_sess_get_ll_param(uwbs_t *uwbs, uint32_t conn_id);

/**
 * @brief   Data message send to a BYPASS link
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle session handle
 * @param[in]   dest logical address of the application data recipient
 * @param[in]   data data to be sent
 * @param[in]   bytes number of bytes of @p data
 * @warning Please note the following limitations
 *          - Deny if this session was not in active state or this session was suspended
 *          - @p bytes must less than MAX_DATA_MESSAGE_SIZE and SESSION_QUERY_DATA_SIZE_IN_RANGING_RSP
 *          - Don't allow sumbit new data message while we are sending one
 *          - Make sure the LLM of this session is BYPASS
 * @important You shall get device capabilities before sending any data message
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_send_byp_data_pkt(uwbs_t *uwbs, uint32_t handle, uint8_t dest[8], uint8_t const *data, uint16_t bytes);

/**
 * @brief   Data message send to a CO/CL link
 * @param[in]   uwbs UWBS instance
 * @param[in]   conn_id connection identifier
 * @param[in]   data data to be sent
 * @param[in]   bytes number of bytes of @p data
 * @warning Please note the following limitations
 *          - Deny if this session was not in active state or this session was suspended
 *          - @p bytes must less than MAX_DATA_MESSAGE_SIZE and SESSION_QUERY_DATA_SIZE_IN_RANGING_RSP
 *          - Don't allow sumbit new data message while we are sending one
 *          - Make sure the LLM of this session is CO/CL
 * @important You shall get device capabilities before sending any data message
 * @return  Return the request result, refer to @ref uh_err_codes_e
 */
int32_t uh_send_ll_data_pkt(uwbs_t *uwbs, uint32_t conn_id, uint8_t const *data, uint16_t bytes);

/**
 * @brief   Find session handles by session id
 * @param[in]   uwbs UWBS instance
 * @param[in]   id session id
 * @param[out]  handles session handles
 * @note    The depth of @p handles must not less than 10 items
 * @note    The @p handles will not be touched if we could not find any session with the same session @p id
 * @return  Number of session handles that share the same session @p id \n
 *          - -1 @p uwbs not found
 *          - 0 there is none session has the same @p id
 *          - 1 only one session has the same @p id
 *          - others more than one sessions have the same @p id
 */
int32_t uh_sess_id_to_handles(uwbs_t *uwbs, uint32_t id, uint32_t *handles);

/**
 * @brief   Find session id by session handle
 * @param[in]   uwbs UWBS instance
 * @param[in]   handle session handle
 * @param[out]  id session id
 * @note    The @p id will not be touched if we could not find any session with the same session @p handle
 * @return  Number of session ids that share the same session @p handle \n
 *          - -1 @p uwbs not found
 *          - 0 there is none session has the same @p handle
 *          - 1 only one session has the same @p handle
 */
int32_t uh_sess_handle_to_id(uwbs_t *uwbs, uint32_t handle, uint32_t *id);

/**
 * @brief   Kick UCI Host FSM
 * @return  Return the time to wake up in millisecond
 *  @retval UINT32_MAX All things processed, no need to wake up
 *  @retval !UINT32_MAX There are still business to be processed, kick it again after the specified time
 */
uint32_t uh_easy_loop(void);

#ifdef __cplusplus
}
#endif

#endif // _UCI_HOST_EASY_INTF_H_

/** @} */
/** @} */
