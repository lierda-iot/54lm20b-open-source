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
 * @file    pack_sess_cfg.h
 * @brief   Impl the APIs to pack UCI Messages about Session Configuration
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uci_packets
 * @{
 */

#ifndef _UCI_MSG_PACK_SESS_CFG_H_
#define _UCI_MSG_PACK_SESS_CFG_H_

#include "pack_helper.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Pack application parameter @ref UCI_APP_DEVICE_TYPE
 * @param[in]   type device type
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dev_type(uci_dev_type_e type, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_RANGING_ROUND_USAGE
 * @param[in]   usage ranging round usage
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref DS_TWR_DEFER
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_rr_usage(uci_rr_usage_e usage, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_STS_CONFIG
 * @param[in]   sts STS configuration
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref STS_STATIC
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_sts_cfg(uci_sts_cfg_e sts, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_MULTI_NODE_MODE
 * @param[in]   mode ranging scheme
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_multi_node_mode(uci_multi_node_mode_e mode, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_CHANNEL_NUMBER
 * @param[in]   channel channel number
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref UWB_CHANNEL_9
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_ch_num(uci_channel_e channel, uint8_t *out, uint16_t n);
/**
 * @brief   Pack application parameter @ref UCI_APP_NUMBER_OF_CONTROLEES
 * @param[in]   cntrlee number of controlees
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_no_of_cntrlee(uint8_t cntrlee, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DEVICE_MAC_ADDRESS
 * @param[in]   addr MAC address
 * @param[in]   len lenght of @p addr
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    @p len is depends on the type of @ref UCI_APP_MULTI_NODE_MODE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dev_mac_addr(uint8_t const *addr, uint8_t len, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DST_MAC_ADDRESS
 * @param[in]   addr MAC address of peer device
 * @param[in]   len lenght of @p addr
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    @p len is depends on the type of @ref UCI_APP_MULTI_NODE_MODE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dst_mac_addr(uint8_t const *addr, uint8_t len, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_SLOT_DURATION
 * @param[in]   rstu slot duration in RSTU which is 833.33 ns
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 2400 which is 2000 microseconds
 * @note    If you need to convert between different time units, take a look at @ref UCI_US_TO_RSTU and @ref UCI_US_TO_RSTU_ROUND
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_slot_duration(uint16_t rstu, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_RANGING_DURATION
 * @param[in]   ms ranging duration in ms
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 200
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_rng_duration(uint32_t ms, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_STS_INDEX
 * @param[in]   index STS index
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_sts_idx(uint32_t index, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_MAC_FCS_TYPE
 * @param[in]   type FCS type
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref FCS_CRC_16
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_fcs_type(uci_fcs_type_e type, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_RANGING_ROUND_CONTROL
 * @param[in]   control ranging round control which is the bitwise AND result from @ref uci_rr_ctrl_e
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0x03
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_rr_control(uint8_t control, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_AOA_RESULT_REQ
 * @param[in]   req AoA request
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref AOA_REQ_DISABLE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_aoa_result_req(uci_aoa_req_e req, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_SESSION_INFO_NTF_CONFIG
 * @param[in]   ntf ranging data ntf
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref SESS_INFO_NTF_ENABLE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_info_ntf_cfg(uci_sess_info_ntf_cfg_e ntf, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_NEAR_PROXIMITY_CONFIG
 * @param[in]   near lower bound in cm above which the ranging notifications should automatically be enabled if RANGE_DATA_NTF_CONFIG is set to 0x02
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_near_prox_cfg(uint16_t near, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_FAR_PROXIMITY_CONFIG
 * @param[in]   far upper bound in cm above which the ranging notifications should automatically be enabled if RANGE_DATA_NTF_CONFIG is set to 0x02
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 20000
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_far_prox_cfg(uint16_t far, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DEVICE_ROLE
 * @param[in]   role device role
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dev_role(uci_dev_role_e role, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_RFRAME_CONFIG
 * @param[in]   rframe ranging frame type
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref RFRAME_SP3
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_rframe_cfg(uci_rframe_type_e rframe, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_RSSI_REPORTING
 * @param[in]   ops report or not
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref OPS_DISABLE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_rssi_rptg(uci_ops_sw_e ops, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_PREAMBLE_CODE_INDEX
 * @param[in]   ci code index
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref BPRF_PA_CI_10
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_pa_ci(uci_pa_ci_e ci, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_SFD_ID
 * @param[in]   id SFD id
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref BPRF_SFD_2
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_sfd_id(uci_sfd_id_e id, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_PSDU_DATA_RATE
 * @param[in]   rate data rate
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref PSDU_DR_6M8
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_psdu_dr(uci_psdu_dr_e rate, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_PREAMBLE_DURATION
 * @param[in]   dura preamble duration
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref PSR_SYMBOLS_64
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_pa_dur(uci_pa_dur_e dura, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_LINK_LAYER_MODE
 * @param[in]   mode mode
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref LLM_BYPASS
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_link_layer_mode(uci_ll_mode_e mode, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DATA_REPETITION_COUNT
 * @param[in]   rept repetition counts
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    - 0 No repetition \n
 *          - 0xFF Repeat infinite number of times \n
 *          - other repeat specified times \n
 *          - default value of this parameter is 0
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_data_rept_count(uint8_t rept, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_RANGING_TIME_STRUCT
 * @param[in]   stru ranging struct
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref BLOCK_BASED
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_rng_time_struct(uci_rng_time_stru_e stru, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_SLOTS_PER_RR
 * @param[in]   slots slots per ranging round
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 25
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_slots_per_rr(uint8_t slots, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_AOA_BOUND_CONFIG
 * @param[in]   az_lower lower bound in degrees for AoA azimuth, default = -180
 * @param[in]   az_upper upper bound in degrees for AoA azimuth, default = 180
 * @param[in]   elev_lower lower bound in degrees for AoA elevation, default = -90
 * @param[in]   elev_upper upper bound in degrees for AoA elevation, default = 90
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    for azimuth the allowed value range from -180° to +180° \n
 *          for elevation the allowed value range from -90° to +90°
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_aoa_bound_cfg(float az_lower, float az_upper, float elev_lower, float elev_upper, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_PRF_MODE
 * @param[in]   mode PRF mode
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref BPRF_PRF_62M4
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_prf_mode(uci_prf_mode_e mode, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_CAP_SIZE_RANGE
 * @param[in]   max maximum CAP size (default = SLOTS_PER_RR-1)
 * @param[in]   min maximum CAP size (default = 5)
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_cap_size_range(uint8_t max, uint8_t min, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_TX_JITTER_WINDOW_SIZE
 * @param[in]   j_win the size of the Tx jitter window in microseconds
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_tx_jit_win_size(uint8_t j_win, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_SCHEDULE_MODE
 * @param[in]   mode schedlue mode
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref TIME_SCHEDULE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_sche_mode(uci_sche_mode_e mode, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_KEY_ROTATION
 * @param[in]   rotation enable/disable the key rotation feature during Dynamic STS ranging
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref OPS_DISABLE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_key_rot(uci_ops_sw_e rotation, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_KEY_ROTATION_RATE
 * @param[in]   rate with 2^n being the rotation rate of some keys used during Dynamic STS Ranging
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_key_rot_rate(uint8_t rate, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_SESSION_PRIORITY
 * @param[in]   priority priority value
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 50
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_sess_priority(uint8_t priority, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_MAC_ADDRESS_MODE
 * @param[in]   mode MAC Addressing mode to be used in UWBS
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref MAC_2BYTES_MHR_2BYTES
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_mac_add_mode(uci_mac_addr_mode_e mode, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_VENDOR_ID
 * @param[in]   id Unique ID for vendor. This parameter is used to set vUpper64[15:0] for static STS
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_vend_id(uint8_t const id[2], uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_STATIC_STS_IV
 * @param[in]   iv Arbitrary value for static STS configuration which will be defined by vendor. This parameter is used to set vUpper64[63:16]
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_static_sts_iv(uint8_t const iv[6], uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_NUMBER_OF_STS_SEGMENTS
 * @param[in]   segs Number of STS segments in the RFRAME
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref STS_SEGMENTS_1
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_no_of_sts_segs(uci_sts_segs_e segs, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_MAX_RR_RETRY
 * @param[in]   times Number of failed ranging round (RR) attempts before stopping the session and move the Session State to SESSION_STATE_IDLE
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_max_rr_retry(uint16_t times, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_UWB_INITIATION_TIME
 * @param[in]   time Time taken for UWB initiation in unit of microseconds
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_uwb_init_time(uint64_t time, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_HOPPING_MODE
 * @param[in]   mode hopping mode
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref HOP_MODE_DISABLE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_hop_mode(uci_hop_mode_e mode, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_BLOCK_STRIDE_LENGTH
 * @param[in]   length ranging blocks will be skipped after the completion of current ranging block
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_block_stride_len(uint8_t length, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_RESULT_REPORT_CONFIG
 * @param[in]   config configt the result reports to be included in the RRRM, which is the bitwise AND result from @ref uci_rr_rpt_cfg_e
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0x01
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_result_rpt_cfg(uint8_t config, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_IN_BAND_TERMINATION_ATTEMPT_COUNT
 * @param[in]   count configure how many times an in-band termination signal
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 1
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_inband_term_attemp_count(uint8_t count, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_SUB_SESSION_ID
 * @param[in]   id Sub-Session ID for the controlee device
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_sub_sess_id(uint32_t id, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_BPRF_PHR_DATA_RATE
 * @param[in]   rate PHR data rate in BPRF mode
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref BPRF_PHR_DR_850K
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_bprf_phr_dr(uci_bprf_phr_dr_e rate, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_MAX_NUMBER_OF_MEASUREMENTS
 * @param[in]   meas Configuration parameter to set maximum number of ranging measurements to be executed in a session
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0 means Unlimited
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_max_no_of_meas(uint16_t meas, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_UL_TDOA_TX_INTERVAL
 * @param[in]   interval in the unit of 1200 RSTU (~1ms)
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 2000ms
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_ul_tdoa_tx_intvl(uint32_t interval, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_UL_TDOA_RANDOM_WINDOW
 * @param[in]   window in the unit of 1200 RSTU (~1ms)
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    The possible values for the window shall be 0 ≤ UL_TDOA_RANDOM_WINDOW ≤ UL_TDOA_TX_INTERVAL
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_ul_tdoa_rand_win(uint32_t window, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_STS_LENGTH
 * @param[in]   length number of symbols in an STS segment
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref STS_LENGTH_64
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_sts_len(uci_sts_length_e length, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_SUSPEND_RANGING_ROUNDS
 * @param[in]   ops enable/disable Suspend Ranging for TWR ranging sessions
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref OPS_DISABLE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_suspend_rrs(uci_ops_sw_e ops, uint8_t *out, uint16_t n);
/**
 * @brief   Pack application parameter @ref UCI_APP_UL_TDOA_NTF_REPORT_CONFIG
 * @param[in]   interval time interval has passed since the last notification, in ms(Default = 0)
 * @param[in]   blinks Number of Blink UTM count (Default= 1)
 * @param[in]   events Specifies the RX events that shall be reported as OWR UL-TDoA Measurement
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    for @p events   \n
 *          - 0 Only received msgs with Status STATUS_OK shall be reported as OWR UL-TDoA Measurement Results (default)
 *          - 1 All RX events shall be reported as OWR UL-TDoA Measurement Results
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_ul_tdoa_ntf_rpt_cfg(uint8_t interval, uint8_t blinks, uint8_t events, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_UL_TDOA_DEVICE_ID
 * @param[in]   len length of UL-TDoA Device ID
 * @param[in]   id device id
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref UT_ID_ABSENCE
 * @note    rules to determin the device    \n
 *          - @ref UT_ID_ABSENCE no device
 *          - @ref UT_ID_16_BIT id[0:1] is the device id
 *          - @ref UT_ID_32_BIT id[0:3] is the device id
 *          - @ref UT_ID_64_BIT id[0:7] is the device id
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_ul_tdoa_dev_id(uci_ut_dev_id_len_e len, const uint8_t id[8], uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_UL_TDOA_TX_TIMESTAMP
 * @param[in]   tts Presence and length of TX timestamps in UTMs
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref UT_TX_TS_ABSENCE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_ul_tdoa_tx_ts(uci_ut_tx_ts_e tts, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_MIN_FRAMES_PER_RR
 * @param[in]   min Minimum number of frames to be transmitted in a ranging round
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 4
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_min_frames_per_rr(uint8_t min, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_MTU_SIZE
 * @param[in]   mtu the maximum size of allowed payload size to be transmitted in a frame
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_mtu_size(uint16_t mtu, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_INTER_FRAME_INTERVAL
 * @param[in]   interval interval between the Ranging Frames transmitted in the “OWR for AoA Measurement” ranging round
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 1 millisecond
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_inter_frame_intvl(uint8_t interval, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DL_TDOA_RANGING_METHOD
 * @param[in]   meth ranging round method
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref UT_TX_TS_ABSENCE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dl_tdoa_rng_method(uci_dt_rng_meth_e meth, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DL_TDOA_TX_TIMESTAMP_CONF
 * @param[in]   cfg the time base and length of TX timestamps included in DTM messages
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    @p cfg is the sum of part of the elements of @ref uci_dt_tx_ts_cfg_e
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dl_tdoa_tx_ts_conf(uint8_t cfg, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DL_TDOA_HOP_COUNT
 * @param[in]   inc Presence of Hop Count field in Poll DTMs from Initiator DT-Anchors in DL-TDoA
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is not available, you must assign one
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dl_tdoa_hop_count(uci_ops_sw_e inc, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DL_TDOA_ANCHOR_CFO
 * @param[in]   inc Presence of DT-Anchor CFO estimates in Response DTM messages
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref INFO_ABSENCE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dl_tdoa_anch_cfo(uci_ops_sw_e inc, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DL_TDOA_ANCHOR_LOCATION
 * @param[in]   loca Presence of DT-Anchor location in DTM messages and location configuration
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dl_tdoa_anch_loca(uci_dt_anch_loca_v1_t *loca, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DL_TDOA_TX_ACTIVE_RANGING_ROUNDS
 * @param[in]   present Presence of active ranging round information in Poll and Response DTM messages
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref INFO_ABSENCE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dl_tdoa_tx_active_rrs(uci_ops_sw_e present, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DL_TDOA_BLOCK_SKIPPING
 * @param[in]   skip configure the number of blocks that shall be skipped by a DT-Tag between two active ranging blocks
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0x00 which means no block skipping
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dl_tdoa_block_skipping(uint8_t skip, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DL_TDOA_TIME_REFERENCE_ANCHOR
 * @param[in]   ops Set or reset a DT-Anchor to be the time reference of the block structure of a DL-TDoA network
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref OPS_DISABLE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dl_tdoa_time_ref_anch(uci_ops_sw_e ops, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter for session key @ref UCI_APP_SESSION_KEY
 * @param[in]   key_len length of session key (16 or 32 bytes)
 * @param[in]   key to session key
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_sess_key(uint8_t key_len, uint8_t const *key, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter for session key @ref UCI_APP_SUB_SESSION_KEY
 * @param[in]   key_len length of session key (16 or 32 bytes)
 * @param[in]   key to session key
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_sub_sess_key(uint8_t key_len, uint8_t const *key, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_SESSION_DATA_TRANSFER_STATUS_NTF_CONFIG
 * @param[in]   ops used to configure the SESSION_DATA_TRANSFER_STATUS_NTF
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref OPS_DISABLE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_data_xfer_stat_ntf_conf(uci_ops_sw_e ops, uint8_t *out, uint16_t n);
/**
 * @brief   Pack application parameter @ref UCI_APP_SESSION_TIME_BASE
 * @param[in]   tb set reference time feature
 * @param[in]   handle reference session handle
 * @param[in]   offset session offset time in us
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref OPS_DISABLE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_time_base(uci_sess_ref_tb_e tb, uint32_t handle, uint32_t offset, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DL_TDOA_RESPONDER_TOF
 * @param[in]   inc whether a DT-Anchor with the Responder role in a ranging roundshall include the estimated Responder ToF Result in a Response DTM
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref VAL_EXCLUDE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dl_tdoa_resp_tof(uci_ops_sw_e inc, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_SECURE_RANGING_NEFA_LEVEL
 * @param[in]   level PHY-layer security level in the form of an upper limit on the permissible NEFA
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref SEC_NEFA_LEVEL_LOOSE
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_secure_rng_nefa_level(uci_sec_nefa_level_e level, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_SECURE_RANGING_CSW_LENGTH
 * @param[in]   length length of the PHY-layer critical search window (CSW), in the unit of 0.25 meter
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 4 which means 2 meters
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_secure_rng_csw_len(uint8_t length, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_APPLICATION_DATA_ENDPOINT
 * @param[in]   ep length of the PHY-layer critical search window (CSW), in the unit of 0.25 meter
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref NON_SEC_EP_2_HOST | @ref SEC_EP_2_HOST
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_app_data_endp(uci_sess_data_endp_e ep, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_OWR_AOA_MEASUREMENT_NTF_PERIOD
 * @param[in]   period periodicity in which the aggregated OWR AoA measurement is reported in SESSION_INFO_NTF
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    allowed values \n
 *          - 0 SESSION_INFO_NTF sent for every received OWR Advertisement frame (default)
 *          - 1 SESSION_INFO_NTF is sent once after MIN_FRAMES_PER_RR number of AoA measurements are aggregated
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_owr_aoa_meas_ntf_period(uci_aoa_meas_ntf_prd_e period, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DL_TDOA_ANCHOR_LOCATION_V2
 * @param[in]   loca Presence of DT-Anchor location in DTM messages and location configuration
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dl_tdoa_anch_loca_v2(uci_dt_anch_loca_v2_t *loca, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DL_TDOA_MEASUREMENT_NTF_V2
 * @param[in]   ver Configuration to report type of DL-TDoA Ranging Measurement Result v1 or v2
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref DT_MEAS_NTF_V1
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dl_tdoa_meas_ntf_v2(uci_dt_meas_ntf_v_e ver, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DL_TDOA_RRS_PER_BLOCK
 * @param[in]   rrs highest ranging round index + 1 that is utilized in a ranging block by the DLTDoA session
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dl_tdoa_rrs_per_block(uint8_t rrs, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_DL_TDOA_SUPERCLUSTER_ID
 * @param[in]   id an Initiator DT anchor to a supercluster
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_dl_tdoa_supercluster_id(uint8_t id, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_CCC_HOP_MODE_KEY
 * @param[in]   key key to generate hopping sequence
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_ccc_hop_mode_key(uint32_t key, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_CCC_RESPONDER_SLOT_INDEX
 * @param[in]   index used to choose responder index in two way ranging. Starting from zero
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_ccc_resp_slot_idx(uint8_t index, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_CCC_RANGING_PROTOCOL_VER
 * @param[in]   ver version of the ranging protocol
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_ccc_rng_proto_ver(uint16_t ver, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_CCC_UWB_CONFIG_ID
 * @param[in]   id PHY parameters configuration id defined by CCC
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_ccc_uwb_cfg_id(uint16_t id, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_CCC_PULSESHAPE_COMBO
 * @param[in]   combo Pulse shape combinations
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is @ref PULSESHAPE_COMBO_00
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_ccc_ps_combo(uci_ccc_ps_combo_e combo, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_CCC_URSK_TTL
 * @param[in]   ttl URSK expiration time, in minutes
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 0x2D0
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_ccc_ursk_ttl(uint16_t ttl, uint8_t *out, uint16_t n);

/**
 * @brief   Pack application parameter @ref UCI_APP_CCC_RESPONDER_PARTICIPATION_CONFIG
 * @param[in]   config Responder device participation configuration
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @note    default value of this parameter is 1
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_ccc_resp_part_cfg(uint8_t config, uint8_t *out, uint16_t n);

/**
 * @brief  Pack application parameter @ref UCI_APP_ALIRO_MAC_MODE
 * @param[in]  mode mac mode
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_aliro_mac_mode(uint8_t mode, uint8_t *out, uint16_t n);

/**
 * @brief  Pack application parameter @ref UCI_APP_ALIRO_FINAL_DATA2_FLAG
 * @param[in]  flag data2 flag
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_aliro_final_data2_flag(uint8_t flag, uint8_t *out, uint16_t n);

/**
 * @brief  Pack application parameter @ref UCI_APP_FILTER_CONFIG
 * @param[in]  enable filter enable flag
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_filter_cfg(uint8_t enable, uint8_t *out, uint16_t n);

/**
 * @brief Pack application parameter @ref UCI_APP_TX_POWER_LEVEL_CONFIG
 * @param[in]  level tx power level
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_tx_power_level_cfg(uint8_t level, uint8_t *out, uint16_t n);

/**
 * @brief Pack application parameter @ref UCI_APP_RX_ANTENNA_MODE
 * @param[in]  mode rx antenna mode
 * @param[out]  out to store parameter in TLV format
 * @param[in]   n available room in bytes of @p out
 * @return  size of TLV in bytes
 */
uint16_t uci_sess_tx_antenna_mode_cfg(uci_rx_ant_mode_e mode, uint8_t *out, uint16_t n);

/**
 * @brief   Create a session
 * @param[in]   session the session id
 * @param[in]   type session type
 * @note    Before calling all session or ranging related APIs, you should create a session first
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_init(uint32_t session, uci_sess_type_e type);

/**
 * @brief   Destroy the specified session
 * @param[in]   handle the session handle to be destroyed
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_deinit(uint32_t handle);

/**
 * @brief   Configure parameters defined in @ref uci_app_cfg_tag_e
 * @param[in]   handle the session handle to be set
 * @param[in]   tlvs tlv items
 * @param[in]   num number of @p tlvs
 * @param[in]   tlen lenght of @p tlvs in bytes
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_set_app_cfg(uint32_t handle, uint8_t const *tlvs, uint8_t num, uint16_t tlen);

/**
 * @brief   Get parameters defined in @ref uci_app_cfg_tag_e
 * @param[in]   handle the session handle to be queried
 * @param[in]   tags parameters list
 * @param[in]   num number of tags
 * @param[in]   tlen length of @p tags incase we got 2 octets IDs
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_get_app_cfg(uint32_t handle, uint8_t const *tags, uint8_t num, uint16_t tlen);

/**
 * @brief   Get the number of sessions created for this UWBS
 * @note    Operation results are described by @ref uci_sess_count_t
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_get_count(void);

/**
 * @brief   Get the status of the specified handle
 * @param[in]   handle the session handle to be queried
 * @note    The obtained result is described by @ref uci_sess_state_t, and the session state is described by @ref uci_sess_state_e
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_get_state(uint32_t handle);

/**
 * @brief   Update the multicast address list of the specified handle
 * @param[in]   handle the session handle to be updated
 * @param[in]   type update type, add or delete
 * @param[in]   controlee the multicast object to be updated
 * @param[in]   num number of multicast to be updated
 * @note    UWBS first responds to the update request result, and then informs the update result through @ref uci_sess_mcast_t
 * @note    According to the UCI Spec @p num must not greater than 8 nor smaller than 1
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_upd_cntrlr_mcast_list(uint32_t handle, uci_mcast_upd_type_e type, uci_mcast_ctrlee_t const *controlee, uint8_t num);

/**
 * @brief   Configure the active ranging round indexes of a DT-Anchor within a Ranging Block
 * @param[in]   handle the session handle to be updated
 * @param[in]   rr ranging rounds configuration
 * @param[in]   num no. of ranging rounds in which a UWBS is active as DT-Anchor
 * @note    Operation results are described by @ref uci_sess_dt_anch_rr_t
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_upd_dt_anch_rrs(uint32_t handle, uci_upd_dt_anch_rr_t *rr, uint8_t num);

/**
 * @brief   Configure the active ranging round indexes of a DT-Tag within a Ranging Block
 * @param[in]   handle the session handle to be updated
 * @param[in]   indexes List of the @p rounds active ranging round indexes where the UWBS shalllisten for DL-TDoA messages from DT-Anchors
 * @param[in]   rounds no. of ranging rounds in which a UWBS is active as DT-Tag
 * @note    Operation results are described by @ref uci_sess_dt_tag_rr_t
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_upd_dt_tag_rrs(uint32_t handle, uint8_t const *indexes, uint8_t rounds);

/**
 * @brief   Query the max Application Data size which the UWBS is able to send within one Ranging Round
 * @param[in]   conn_id the connection identifier
 * @note    Operation results are described by @ref uci_sess_q_rng_dsize_t
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_q_dsize_in_rng(uint32_t conn_id);

/**
 * @brief   Setting the configuration of a Controller of Hybrid UWB Scheduling
 * @param[in]   handle the session handle to be updated
 * @param[in]   phases List
 * @param[in]   num Number of CFP or CAP Phases inside the HUS ranging round
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_set_hus_cntrlr_cfg(uint32_t handle, uci_hus_cntrlr_cfg_t const *phases, uint8_t num);

/**
 * @brief   Setting the configuration of a Controlee of Hybrid UWB Scheduling
 * @param[in]   handle the session handle to be updated
 * @param[in]   handles Session Handle of the Phase
 * @param[in]   num Number of CFP or CAP Phases inside the HUS ranging round
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_set_hus_cntrlee_cfg(uint32_t handle, uint32_t const *handles, uint8_t num);

/**
 * @brief   Manage and control the scheduling for a dedicated data transfer
 * @param[in]   handle the session handle to be updated
 * @param[in]   rept automatic data transfer extension
 * @param[in]   ext_addr mac address is extended or short
 * @param[in]   bitmap slot bitmap size
 * @param[in]   dtpml  configuration of data transmission slots
 * @param[in]   num Number of @p dtmpl
 * @return  a msg pnode which contains all packet segmentations
 */
uci_msg_pnode_t *uci_sess_dtpcm_cfg(uint32_t handle, bool rept, bool ext_addr,
    uci_dtpcm_bitmap_e bitmap, uci_dtpcm_dtpml_t const *dtpml, uint8_t num);

#ifdef __cplusplus
}
#endif

#endif // _UCI_MSG_PACK_SESS_CFG_H_

/** @} */
