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
 * @file    types_sess_cfg.h
 * @brief   Impl the data types used to configure the sessions
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uci_types
 * @{
 */

#ifndef _UCI_TYPES_SESSION_CFG_H_
#define _UCI_TYPES_SESSION_CFG_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Reason codes for session state change
 */
typedef enum {
    STATE_CHANGE_WITH_SESSION_MANAGEMENT_COMMANDS   = 0x00,     /*!< Changed by UCI command */
    MAX_RANGING_ROUND_RETRY_COUNT_REACHED           = 0x01,     /*!< Number of retries to reach the specified value */
    MAX_NUMBER_OF_MEASUREMENTS_REACHED              = 0x02,     /*!< Number of measurements to reach the specified value */
    SESSION_SUSPEND_RANGING_ROUND_ENABLED           = 0x03,     /*!< The Suspend Ranging condition is entered */
    SESSION_SUSPEND_RANGING_ROUND_DISABLED          = 0x04,     /*!< The Suspend Ranging condition is exited */
    SESSION_STOPPED_DUE_TO_INBAND_SIGNAL            = 0x05,     /*!< Ranging is stopped due to Stop Ranging bit is set to 1 in the received Ranging Control Message (RCM) at Responder */
    ERROR_INVALID_UL_TDOA_RANDOM_WINDOW             = 0x1D,     /*!< When @ref UCI_APP_UL_TDOA_RANDOM_WINDOW > @ref UCI_APP_UL_TDOA_TX_INTERVAL */
    ERROR_MIN_FRAMES_PER_RR_NOT_SUPPORTED           = 0x1E,     /*!< The value of UWBS cannot transmit the configured MIN_FRAMES_PER_RR parameter within the RANGING_DURATION parameter value */
    ERROR_INTER_FRAME_INTERVAL_NOT_SUPPORTED        = 0x1F,     /*!< The value of the INTER_FRAME_INTERVAL Application (APP) parameter exceeds the RANGING_DURATION parameter value */
    ERROR_SLOT_LENGTH_NOT_SUPPORTED                 = 0x20,     /*!< Slot length not supported */
    ERROR_INSUFFICIENT_SLOTS_PER_RR                 = 0x21,     /*!< Slots per ranging round is not enough to complete ranging */
    ERROR_MAC_ADDRESS_MODE_NOT_SUPPORTED            = 0x22,     /*!< Address mode not supported */
    ERROR_INVALID_RANGING_DURATION                  = 0x23,     /*!< Ranging interval not supported */
    ERROR_INVALID_STS_CONFIG                        = 0x24,     /*!< STS configuration is illegal */
    ERROR_INVALID_RFRAME_CONFIG                     = 0x25,     /*!< RFRAME type is illegal */
    ERROR_HUS_NOT_ENOUGH_SLOTS                      = 0x26,     /*!< the cumulated slots exceeds the number of slots per ranging round of the HUS Primary Session */
    ERROR_HUS_CFP_PHASE_TOO_SHORT                   = 0x27,     /*!< the allocated slots for a CFP Phase is less than the required CFP size for the ranging round usage and the number of cntrlee */
    ERROR_HUS_CAP_PHASE_TOO_SHORT                   = 0x28,     /*!< the allocated slots for a CAP Phase is less than the minimum CAP size configuration parameter of the corresponding Secondary Session */
    ERROR_HUS_OTHERS                                = 0x29,     /*!< for any other failure for a HUS session */
    ERROR_SESSION_KEY_NOT_FOUND                     = 0x2A,     /*!< a dynamic STS supported UWBS which works with Provisioned STS mode but can not fetch the Session Key from the Secure Component */
    ERROR_SUB_SESSION_KEY_NOT_FOUND                 = 0x2B,     /*!< the UWBS can not fetch a sub-session key from Host nor Secure Component */
    ERROR_INVALID_PREAMBLE_CODE_INDEX               = 0x2C,     /*!< Invalid preamble code index */
    ERROR_INVALID_SFD_ID                            = 0x2D,     /*!< Invalid SFD Id */
    ERROR_INVALID_PSDU_DATA_RATE                    = 0x2E,     /*!< Invalid PSDU data rate */
    ERROR_INVALID_PHR_DATA_RATE                     = 0x2F,     /*!< Invalid PHR data rate */
    ERROR_INVALID_PREAMBLE_DURATION                 = 0x30,     /*!< Invalid preamble duration */
    ERROR_INVALID_STS_LENGTH                        = 0x31,     /*!< Invalid STS Lenght */
    ERROR_INVALID_NUM_OF_STS_SEGMENTS               = 0x32,     /*!< Invalid number of STS segments */
    ERROR_INVALID_NUM_OF_CONTROLEES                 = 0x33,     /*!< Invalid number of cntrlee */
    ERROR_MAX_RANGING_REPLY_TIME_EXCEEDED           = 0x34,
    ERROR_INVALID_DST_ADDRESS_LIST                  = 0x35,
    ERROR_INVALID_OR_NOT_FOUND_SUB_SESSION_ID       = 0x36,
    ERROR_INVALID_RESULT_REPORT_CONFIG              = 0x37,
    ERROR_INVALID_RANGING_ROUND_CONTROL_CONFIG      = 0x38,
    ERROR_INVALID_RANGING_ROUND_USAGE               = 0x39,
    ERROR_INVALID_MULTI_NODE_MODE                   = 0x3A,
    ERROR_RDS_FETCH_FAILURE                         = 0x3B,
    ERROR_REF_UWB_SESSION_NONEXISTENT_OR_NOT_CONFIGURED
                                                    = 0x3C,
    ERROR_REF_UWB_SESSION_RANGING_DURATION_MISMATCH = 0x3D,
    ERROR_REF_UWB_SESSION_INVALID_OFFSET_TIME       = 0x3E,
    ERROR_REF_UWB_SESSION_LOST                      = 0x3F,
    ERROR_DT_ANCHOR_RANGING_ROUNDS_NOT_CONFIGURED   = 0x40,
    ERROR_DT_TAG_RANGING_ROUNDS_NOT_CONFIGURED      = 0x41,
    ERROR_UWB_INITIATION_TIME_EXPIRED               = 0x42,
    ERROR_HUS_INVALID_SLOT_DURATION                 = 0x43,     /*!< SLOT_DURATION for a Secondary Session is not a multiple of the SLOT_DURATION for the HUS Primary Session */
    ERROR_STATUS_CMT3_SEGMENTATION_NOT_POSSIBLE     = 0x44,
    SESSION_STOPPED_DUE_TO_MAX_STS                  = 0xA2,

    /* 0x42 - 0x7F for RFU */
    /* 0x80 - 0xFF for Reserved for Vendor Specific use */
    ERROR_UWBS_FAILURE                              = 0xFF,     /*!< The UWBS is down */
} uci_sess_state_chg_reason_e;

/**
 * @brief   Session Data Transfer Status
 */
typedef enum {
    DXFER_STATUS_REPETITION_OK              = 0x00,     /*!< Only applicable for OWR ranging methods */
    DXFER_STATUS_OK                         = 0x01,     /*!< for TWR sessions
                                                                - it means the Application Data transmission over the UWB radio channel is completed
                                                            for OWR sessions
                                                                - it means the Application Data transmission over the UWBS radio channel and \n
                                                                    its repetitions of DATA_REPETITION_COUNT is completed
                                                            for Data Transfer Only sessions
                                                                - it means the Application Data transmission over the UWB radio channel is completed and \n
                                                                    the associated SDU is acknowledged
                                                        */
    DXFER_STATUS_ERROR_DATA_TRANSFER        = 0x02,     /*!< Application Data couldn’t be sent due to an unrecoverable error */
    DXFER_STATUS_ERROR_NO_CREDIT_AVAILABLE  = 0x03,     /*!< DATA_MESSAGE_SND/LL_DATA_MESSAGE_SND is not accepted as no credit is available */
    DXFER_STATUS_ERROR_REJECTED             = 0x04,     /*!< This status code is applicable to the following cases
                                                            - DATA_MESSAGE_SND/LL_DATA_MESSAGE_SND packet sent in wrong state
                                                            - The UCI Data Message (sent over one or multiple UCI Data Packets) exceeds MAX_DATA_MESSAGE_SIZE
                                                            - Application Data Size exceeds the maximum size that can be sent in one Ranging Round
                                                            - In a data transfer only session, no slots were available to send the Application Data
                                                        */
    DXFER_STATUS_SESSION_TYPE_NOT_SUPPORTED = 0x05,     /*!< Data transfer is not supported for given session type */
    DXFER_STATUS_ERROR_DATA_TRANSFER_IS_ONGOING
                                            = 0x06,     /*!< Application Data is being transmitted and the number of configured DATA_REPETITION_COUNT transmissions is not yet completed */
    DXFER_STATUS_INVALID_FORMAT             = 0x07,     /*!< The format of the command DATA_MESSAGE_SND/LL_DATA_MESSAGE_SND associated with this notification is incorrect */
    DXFER_STATUS_INVALID_LL_CONNECT_ID      = 0x08,     /*!< The given LL_CONNECT_ID in LL_DATA_MESSAGE_SND is not valid */
    DXFER_STATUS_SDU_SIZE_ERROR             = 0x09,     /*!< Maximum SDU size exceeded */
    DXFER_STATUS_ERROR_RANGING_ROUND_IS_SUSPENDED
                                            = 0x0A,     /*!< Ranging round is suspended */
} uci_sess_dxfer_stat_e;

/**
 * @brief   session type
 */
typedef enum {
    RANGING_SESSION                 = 0x00,     /*!< General ranging session without in-band data */
    RANGING_INBAND_DATA_SESSION     = 0x01,     /*!< Raning and in-band data session */
    DEDICATED_DATA_XFER_SESSION     = 0x02,     /*!< Dedicated data transfer session */
    RANGING_ONLY_SECONDARY_SESSION  = 0x03,     /*!< Ranging-only Secondary Session */
    INBAND_DATA_SECONDARY_SESSION   = 0x04,     /*!< In-band data Secondary Session */
    RANGING_DATA_SECONDARY_SESSION  = 0x05,     /*!< Ranging-with-data Secondary Session */
    HUS_PRIMARY_SESSION             = 0x9F,     /*!< HUS Primary Session */
    CCC_RANGING_SESSION             = 0xA0,     /*!< CCC ranging session */
    ANDROID_RANGING_SESSION         = 0xA1,     /*!< Android ranging session */
    ALIRO_RANGING_SESSION           = 0xA2,     /*!< Aliro ranging session */
    DEVICE_TEST_MODE                = 0xD0,     /*!< Device Test Mode */
    CUSTOM_RANGING_SESSION          = 0xFC,     /*!< MKSemi defined ranging scheme */
    VEND_ALONE_RADAR_SESSION        = 0xFE,     /*!< Radar only */
} uci_sess_type_e;

/**
 * @brief   Session state
 */
typedef enum {
    SESSION_STATE_INIT      = 0,        /*!< Session has been initialized */
    SESSION_STATE_DEINIT    = 1,        /*!< Session has been deinitialized */
    SESSION_STATE_ACTIVE    = 2,        /*!< Session is active */
    SESSION_STATE_IDLE      = 3,        /*!< Session is idle */

    /* 0x04 - 0xFF for RFU */
    SESSION_STATE_PEND      = 0xF0,     /*!< Session is pending to init */
} uci_sess_state_e;

/**
 * @brief   Session handle
 */
typedef struct {
    uint32_t    handle;        /*!< Session handle */
} uci_sess_init_t;

/**
 * @brief   Session state change
 */
typedef struct {
    uint32_t    handle;         /*!< session handle */
    uint8_t     state;          /*!< @ref uci_sess_state_e */
    uint8_t     code;           /*!< @ref uci_sess_state_chg_reason_e */
} uci_sess_stat_ntf_t;

/**
 * @brief   Number of sessions
 */
typedef struct {
    uint8_t     count;
} uci_sess_count_t;

/**
 * @brief   Session state
 */
typedef struct {
    uint8_t     state;          /*!< @ref uci_sess_state_t */
} uci_sess_state_t;

/**
 * @brief multicast list update type
 */
typedef enum {
    ADD_CONTROLEES              = 0x00,     /*!< Update the multicast list by adding requested controlee short address */
    DEL_CONTROLEES              = 0x01,     /*!< Delete the requested short address from multicast list */
    ADD_CONTROLEES_WITH_16B_SSK = 0x02,     /*!< Add the Controlee with its 16-octet Sub-Session Key to the multicast list */
    ADD_CONTROLEES_WITH_32B_SSK = 0x03,     /*!< Add the Controlee with its 32-octet Sub-Session Key to the multicast list */
} uci_mcast_upd_type_e;

/**
 * @brief   Multicast list update status codes
 */
typedef enum {
    M_STATUS_OK_MULTICAST_LIST_UPDATE       = 0x00,     /*!< if the multicast list is updated (Add/Delete) successfully for the given Controlee */
    M_STATUS_ERROR_MULTICAST_LIST_FULL      = 0x01,     /*!< if the multicast is full */
    M_STATUS_ERROR_KEY_FETCH_FAIL           = 0x02,     /*!< if Session Key fetch from Secure Component is failed */
    M_STATUS_ERROR_SUB_SESSION_ID_NOT_FOUND = 0x03,     /*!< if Sub-Session ID is not found in Secure Component */
    M_STATUS_ERROR_SUB_SESSION_KEY_NOT_FOUND
                                            = 0x04,     /*!< if Sub-Session Key is not found in Secure Component */
    M_STATUS_ERROR_SUB_SESSION_KEY_NOT_APPLICABLE
                                            = 0x05,     /*!< if Sub-Session Key is configured with STS_CONFIG value is other than 0x04 */
    M_STATUS_ERROR_SESSION_KEY_NOT_FOUND    = 0x06,     /*!< if Sub-Session Key is configured but SESSION_KEY App configuration parameter is not programmed */
    M_STATUS_ERROR_ADDRESS_NOT_FOUND        = 0x07,     /*!< if its short address is not found while deleting its entry from multicast list */
    M_STATUS_ERROR_ADDRESS_ALREADY_PRESENT  = 0x08,     /*!< if its short address is already present in the multicast list */

    /* 0x09 - 0x1F for RFU */
} uci_mcast_stat_e;

/**
 * @brief   Controlee info of Multicast list update
 */
typedef struct {
    uint8_t     mac[2];         /*!< MAC */
    uint32_t    sub_session;    /*!< Sub Session ID */
    uint8_t     ssk[0];         /*!< Sub Session Key */
} uci_mcast_ctrlee_t;

/**
 * @brief   Multicast list status
 */
typedef struct {
    uint8_t     mac[2];         /*!< MAC */
    uint8_t     status;         /*!< @ref uci_mcast_stat_e */
} uci_mcast_stat_t;

/**
 * @brief   Status of Multicast list(From Response of UWBS)
 */
typedef struct {
    uint8_t     num;            /*!< Number of multicast list */
    uci_mcast_stat_t
        const   *cntrlees;       /*!< Status of multicast list */
} uci_sess_mcast_t;

/**
 * @brief   Status of Multicast list(From Notificaton of UWBS)
 */
typedef struct {
    uint32_t    handle;         /*!< session handle */
    uint8_t     num;            /*!< Number of multicast list */
    uci_mcast_stat_t
        const   *cntrlees;       /*!< Status of multicast list */
} uci_sess_mcast_ntf_t;

/**
 * @brief   update DL-TDoA anchor ranging rounds
 */
typedef struct {
    uint8_t     round_idx;      /*!< Ranging Round Index to activate */
    uint8_t     role;           /*!< Represents the ranging role within the ranging round   \n
                                    - 0x00 Responder DT-Anchor   \n
                                    - 0x01 Initiator DT-Anchor
                                */
    // Subsequent fields are only present if Ranging Role is Initiator DT-Anchor
    uint8_t     no_of_resp;     /*!< Number of Responders */
    uint8_t     addr_len;       /*!< lenght of address, take a look at @ref UCI_APP_MAC_ADDRESS_MODE */
    uint8_t     *mac;           /*!< Responder MAC List for the specified ranging round as Initiator DT-Anchor  \n*/
    uint8_t     slot_sche;      /*!< Responder slot presence \n
                                    - 0x00 responder slots shall be implicitly obtained from the order of the Responder MAC Address list above \n
                                    - 0x01 responder slot shall be explicitly by next field
                                */
    uint8_t     *slots;         /*!< Slot indexes assigned for Responder transmissions and the length shall equal to uci_upd_dt_anch_rr_t::no_of_resp */
} uci_upd_dt_anch_rr_t;

/**
 * @brief   Response of configuration of DT-Anchor ranging rounds
 */
typedef struct {
    uint8_t     no_of_rr;       /*!< Number of ranging rounds (N) that could not be activated */
    uint8_t const *indexes;     /*!< List of the N Ranging Round indexes that could not be activated */
} uci_sess_dt_anch_rr_t;

/**
 * @brief   Response of configuration of DT-Tag ranging rounds
 */
typedef struct {
    uint8_t     no_of_rr;       /*!< Number of ranging rounds (N) that could not be activated */
    uint8_t const *indexes;     /*!< List of the N Ranging Round indexes that could not be activated */
} uci_sess_dt_tag_rr_t;

/**
 * @brief   Reponse of Data size in ranging
 */
typedef struct {
    uint32_t    conn_id;        /*!< Connection Identifier */
    uint8_t     status;         /*!< @ref uci_stat_e*/
    uint16_t    size;           /*!< Max Application Data size which the UWBS is able to send within a single Ranging Round */
} uci_sess_q_rng_dsize_t;

/**
 * @brief   Configuration of HUS controller
 */
typedef struct {
    uint32_t    sess;           /*!< Session ID of secondary Session of the phase */
    uint16_t    start_slot_idx; /*!< Slot index of the 1st slot of the Phase. Allowed range: 1 �2767 */
    uint16_t    end_slot_idx;   /*!< Slot index of the last slot of the Phase.Allowed range: 1 �2767 */
    uint8_t     msg_ctrl;       /*!< Message control \n
                                    b0: MAC addressing mode of the Controller of the Phase \n
                                        0b0 = Short MAC address \n
                                        0b1 = Extended MAC address \n
                                    b1: Phase type \n
                                        0b0 = CFP \n
                                        0b1 = CAP \n
                                    b7-b2 \n
                                        RFU \n
                                */
    uint8_t     mac[8];         /*!< MAC address of the Controller of this Phase */
} uci_hus_cntrlr_cfg_t;

/**
 * @brief   DTPCM slot bitmap size
 */
typedef enum {
    DTPCM_BITMAP_SLOTS_8    = 0,
    DTPCM_BITMAP_SLOTS_16   = 1,
    DTPCM_BITMAP_SLOTS_32   = 2,
    DTPCM_BITMAP_SLOTS_64   = 3,
    DTPCM_BITMAP_SLOTS_128  = 4,
    DTPCM_BITMAP_SLOTS_256  = 5,
    DTPCM_BITMAP_SLOTS_512  = 6,
    DTPCM_BITMAP_SLOTS_NONE = 7,
} uci_dtpcm_bitmap_e;

/**
 * @brief   Data Transfer Protocol Management List
 */
typedef struct {
    uint8_t     *mac;       /*!< MAC address for which data transmission slots are configured */
    uint8_t     *bitmap;    /*!< The Slot Bitmap contains the ranging slot assign for the device identified by the MAC address of this element. */
    uint8_t     stop;       /*!< Data Transfer status */
} uci_dtpcm_dtpml_t;

/**
 * @brief State of DTPCM configuration
 */
typedef enum {
    STATUS_OK_DTPCM_CONFIG_SUCCESS  = 0x00, /*!< Shall be reported when DTPCM with updated configuration has been transmitted */
    STATUS_ERROR_DUPLICATE_SLOT_ASSIGMENT
                                    = 0x01, /*!< Shall be reported when slot assignments is inconsistent, i.e., one slot is assigned to more than one FiRa device */
    STATUS_ERROR_DTPML_OVERSIZE     = 0x02, /*!< May be reported when the configured slot assignments cannot fit within one DTPCM */
} uci_dtpcm_cfg_stat_e;

/**
 * @brief   Notification of session dtpcm configuration
 */
typedef struct {
    uint32_t    handle;         /*!< session handle */
    uint8_t     status;         /*!< @ref uci_dtpcm_cfg_stat_e */
} uci_sess_dtpcm_ntf_t;

/**
 * @brief   Application Configuration Parameters
 */
typedef enum {
    UCI_APP_DEVICE_TYPE                     = 0x00, /*!< @ref uci_dev_type_e */
    UCI_APP_RANGING_ROUND_USAGE             = 0x01, /*!< @ref uci_rr_usage_e */
    UCI_APP_STS_CONFIG                      = 0x02, /*!< @ref uci_sts_cfg_e */
    UCI_APP_MULTI_NODE_MODE                 = 0x03, /*!< @ref uci_multi_node_mode_e*/
    UCI_APP_CHANNEL_NUMBER                  = 0x04, /*!< @ref uci_channel_e */
    UCI_APP_NUMBER_OF_CONTROLEES            = 0x05, /*!< Number of cntrlee(N) 1<=N<=8 */
    UCI_APP_DEVICE_MAC_ADDRESS              = 0x06, /*!< Mac address of the UWBS itself participating in UWB session, 2 or 8 bytes */
    UCI_APP_DST_MAC_ADDRESS                 = 0x07, /*!< MAC Address list(N) for NUMBER_OF_CONTROLEES devices participating in UWB Session */
    UCI_APP_SLOT_DURATION                   = 0x08, /*!< Unsigned integer that specifies duration of a ranging slot in the unit of RSTU */
    UCI_APP_RANGING_DURATION                = 0x09, /*!< Ranging interval in the unit of 1200 RSTU which is 1 ms between beginning of one ranging round to the beginning of the next */
    UCI_APP_STS_INDEX                       = 0x0A, /*!< Test for FiRa, sts_index0 for CCC */
    UCI_APP_MAC_FCS_TYPE                    = 0x0B, /*!< @ref uci_fcs_type_e */
    UCI_APP_RANGING_ROUND_CONTROL           = 0x0C, /*!< @ref uci_rr_ctrl_e */
    UCI_APP_AOA_RESULT_REQ                  = 0x0D, /*!< @ref uci_aoa_req_e */
    UCI_APP_SESSION_INFO_NTF_CONFIG         = 0x0E, /*!< @ref uci_sess_info_ntf_cfg_e */
    UCI_APP_NEAR_PROXIMITY_CONFIG           = 0x0F, /*!< sets the lower bound in cm above which the ranging notifications should automatically */
    UCI_APP_FAR_PROXIMITY_CONFIG            = 0x10, /*!< sets the upper bound in cm above which the ranging notifications should automatically */
    UCI_APP_DEVICE_ROLE                     = 0x11, /*!< @ref uci_dev_role_e */
    UCI_APP_RFRAME_CONFIG                   = 0x12, /*!< @ref uci_rframe_type_e */
    UCI_APP_RSSI_REPORTING                  = 0x13, /*!< Used to enable/disable the report of RSSI in SESSION_INFO_NTF notification */
    UCI_APP_PREAMBLE_CODE_INDEX             = 0x14, /*!< @ref uci_pa_ci_e */
    UCI_APP_SFD_ID                          = 0x15, /*!< @ref uci_sfd_id_e */
    UCI_APP_PSDU_DATA_RATE                  = 0x16, /*!< @ref uci_psdu_dr_e */
    UCI_APP_PREAMBLE_DURATION               = 0x17, /*!< @ref uci_pa_dur_e */
    UCI_APP_LINK_LAYER_MODE                 = 0x18, /*!< Link Layer Mode */
    UCI_APP_DATA_REPETITION_COUNT           = 0x19, /*!< Configure the data repetition count in consecutive OWR Ranging Rounds */
    UCI_APP_RANGING_TIME_STRUCT             = 0x1A, /*!< @ref uci_rng_time_stru_e */
    UCI_APP_SLOTS_PER_RR                    = 0x1B, /*!< Number of slots per ranging round */
    UCI_APP_AOA_BOUND_CONFIG                = 0x1D, /*!< Sets the lower and upper bound in degrees for AoA Azimuth and Elevation */
    UCI_APP_PRF_MODE                        = 0x1F, /*!< @ref uci_prf_mode_e */
    UCI_APP_CAP_SIZE_RANGE                  = 0x20, /*!< Sets the MIN and MAX CAP size to be used by the Controller/Initiator in the Contention-based ranging session */
    UCI_APP_TX_JITTER_WINDOW_SIZE           = 0x21, /*!< specifies the size of the Tx jitter window in microseconds (default = 0) */
    UCI_APP_SCHEDULE_MODE                   = 0x22, /*!< @ref uci_sche_mode_e */
    UCI_APP_KEY_ROTATION                    = 0x23, /*!< @ref uci_ops_sw_e */
    UCI_APP_KEY_ROTATION_RATE               = 0x24, /*!< Key rotation rate parameter defines n, with 2^n being the rotation rate of some keys used during Dynamic STS Ranging, where n is in the range of 0<=n<=15 */
    UCI_APP_SESSION_PRIORITY                = 0x25, /*!< Priority value for a Session */
    UCI_APP_MAC_ADDRESS_MODE                = 0x26, /*!< @ref uci_mac_addr_mode_e */
    UCI_APP_VENDOR_ID                       = 0x27, /*!< Unique ID for vendor. Unique ID for vendor. This parameter is used to set vUpper64[15:0] for static STS */
    UCI_APP_STATIC_STS_IV                   = 0x28, /*!< Arbitrary value for static STS configuration which will be defined by vendor */
    UCI_APP_NUMBER_OF_STS_SEGMENTS          = 0x29, /*!< @ref uci_sts_segs_e */
    UCI_APP_MAX_RR_RETRY                    = 0x2A, /*!< Number of failed ranging round (RR) attempts before stopping the session and move the Session State to SESSION_STATE_IDLE */
    UCI_APP_UWB_INITIATION_TIME             = 0x2B, /*!< Time taken for UWB initiation in unit of 1200 RSTU which is 1ms */
    UCI_APP_HOPPING_MODE                    = 0x2C, /*!< @ref uci_hop_mode_e */
    UCI_APP_BLOCK_STRIDE_LENGTH             = 0x2D, /*!< Block Stride length indicates how many ranging blocks will be skipped after the completion of current ranging block */
    UCI_APP_RESULT_REPORT_CONFIG            = 0x2E, /*!< Used to enable/disable the result reports to be included in the RRRM */
    UCI_APP_IN_BAND_TERMINATION_ATTEMPT_COUNT
                                            = 0x2F, /*!< used to configure how many times an in-band termination signal shall be sent by a controller/initiator to a controlee */
    UCI_APP_SUB_SESSION_ID                  = 0x30, /*!< Sub-Session ID for the controlee device. This config is mandatory, and it is applicable if STS_CONFIG is set to 2 for controlee device*/
    UCI_APP_BPRF_PHR_DATA_RATE              = 0x31, /*!< @ref uci_bprf_phr_dr_e */
    UCI_APP_MAX_NUMBER_OF_MEASUREMENTS      = 0x32, /*!< Set maximum number of ranging measurements to be executed in a session */
    UCI_APP_UL_TDOA_TX_INTERVAL             = 0x33, /*!< Specifies the average transmission interval of Blink UTMs  */
    UCI_APP_UL_TDOA_RANDOM_WINDOW           = 0x34, /*!< Length of the randomization window within which Blink and Synchronization UTMs may be transmitted */
    UCI_APP_STS_LENGTH                      = 0x35, /*!< @ref uci_sts_length_e */
    UCI_APP_SUSPEND_RANGING_ROUNDS          = 0x36, /*!< This configuration allows to enable/disable Suspend Ranging for TWR ranging sessions */
    UCI_APP_UL_TDOA_NTF_REPORT_CONFIG       = 0x37, /*!< UT-Anchor configuration to specify the condition under which UL-TDoA related SESSION_INFO_NTF to be reported */
    UCI_APP_UL_TDOA_DEVICE_ID               = 0x38, /*!< This value shall be used to specify the length and presence of the UL-TDoA Device ID in UTMs */
    UCI_APP_UL_TDOA_TX_TIMESTAMP            = 0x39, /*!< Presence and length of TX timestamps in UTMs */
    UCI_APP_MIN_FRAMES_PER_RR               = 0x3A, /*!< Minimum number of frames to be transmitted in a ranging round */
    UCI_APP_MTU_SIZE                        = 0x3B, /*!< The maximum size of allowed payload size to be transmitted in a frame */
    UCI_APP_INTER_FRAME_INTERVAL            = 0x3C, /*!< Configure the interval between the RFRAMEs transmitted in the “OWR for AoA Measurement�ranging round */
    UCI_APP_DL_TDOA_RANGING_METHOD          = 0x3D, /*!< Specifies whether a DL-TDoA ranging round shall be based on a SS-TWR or a DS-TWR message exchange */
    UCI_APP_DL_TDOA_TX_TIMESTAMP_CONF       = 0x3E, /*!< Configure the type (local time base vs. common time base) and length of TX timestamps included in DTM messages */
    UCI_APP_DL_TDOA_HOP_COUNT               = 0x3F, /*!< Presence of Hop Count field in Poll DTMs from Initiator DT-Anchors in DL-TDoA */
    UCI_APP_DL_TDOA_ANCHOR_CFO              = 0x40, /*!< Presence of DT-Anchor CFO estimates in Response DTM messages */
    UCI_APP_DL_TDOA_ANCHOR_LOCATION         = 0x41, /*!< Presence of DT-Anchor location in DTM messages and location configuration */
    UCI_APP_DL_TDOA_TX_ACTIVE_RANGING_ROUNDS
                                            = 0x42, /*!< Presence of active ranging round information in Poll and Response DTM messages */
    UCI_APP_DL_TDOA_BLOCK_SKIPPING          = 0x43, /*!< Configure the number of blocks that shall be skipped by a DT-Tag between two active ranging blocks */
    UCI_APP_DL_TDOA_TIME_REFERENCE_ANCHOR   = 0x44, /*!< Set or reset a DT-Anchor to be the time reference of the block structure of a DL-TDoA network */
    UCI_APP_SESSION_KEY                     = 0x45, /*!< Session key or USRK for CCC and Aliro, 16 or 32 bytes */
    UCI_APP_SUB_SESSION_KEY                 = 0x46, /*!< Sub-Session key 16 or 32 bytes */
    UCI_APP_SESSION_DATA_TRANSFER_STATUS_NTF_CONFIG
                                            = 0x47, /*!< This parameter is used to configure the SESSION_DATA_TRANSFER_STATUS_NTF */
    UCI_APP_SESSION_TIME_BASE               = 0x48, /*!< Configures a reference time base for the given session */
    UCI_APP_DL_TDOA_RESPONDER_TOF           = 0x49, /*!< This parameter specifies whether a DT-Anchor with the Responder role in a ranging round \n
                                                        shall include the estimated Responder ToF Result in a Response DTM
                                                    */
    UCI_APP_SECURE_RANGING_NEFA_LEVEL       = 0x4A, /*!< This parameter the required PHY-layer security level in the form of an upper limit \n
                                                        on the permissible normalized effective false acceptance rate
                                                    */
    UCI_APP_SECURE_RANGING_CSW_LENGTH       = 0x4B, /*!< The length of the PHY-layer critical search window (CSW) */
    UCI_APP_APPLICATION_DATA_ENDPOINT       = 0x4C, /*!< Local endpoint configuration of the session */
    UCI_APP_OWR_AOA_MEASUREMENT_NTF_PERIOD  = 0x4D, /*!< This parameter is used to configure the periodicity in which the aggregated OWR AoA measurement */
    UCI_APP_DL_TDOA_ANCHOR_LOCATION_V2      = 0x4E, /*!< Presence of DT-Anchor location in DTM messages and location configuration */
    UCI_APP_DL_TDOA_MEASUREMENT_NTF_V2      = 0x4F, /*!< Configuration to report type of DL-TDoA Ranging Measurement Result v1 or v2 in SESSION_INFO_NTF */
    UCI_APP_DL_TDOA_RRS_PER_BLOCK           = 0x50, /*!< Contains the highest ranging round index + 1 that is utilized in a ranging block by the DLTDoA session */
    UCI_APP_DL_TDOA_SUPERCLUSTER_ID         = 0x51, /*!< This ID is used to assign an Initiator DT anchor to a supercluster */

    /* for CCC extension only */
    UCI_APP_CCC_HOP_MODE_KEY                = 0xA0, /*!< Key to generate hopping sequence */
    UCI_APP_CCC_RFU_TAG_0xA1                = 0xA1, /*!< Place holder */
    UCI_APP_CCC_RESPONDER_SLOT_INDEX        = 0xA2, /*!< Choose responder index in two way ranging, counting from 0 */
    UCI_APP_CCC_RANGING_PROTOCOL_VER        = 0xA3, /*!< Version of the ranging protocol */
    UCI_APP_CCC_UWB_CONFIG_ID               = 0xA4, /*!< UWB Configuration ID in the range */
    UCI_APP_CCC_PULSESHAPE_COMBO            = 0xA5, /*!< Pulse shape combinations */
    UCI_APP_CCC_URSK_TTL                    = 0xA6, /*!< URSK expiration time, in minutes (max 12 hours). After this time from setting URSK, the session will go to idle */
    UCI_APP_CCC_RESPONDER_PARTICIPATION_CONFIG
                                            = 0xA7, /*!< Responder device participation configuration. 0 means Responder is not participating in the Ranging Round */
    UCI_APP_CCC_LAST_STS_INDEX_USED         = 0xA8, /*!< This is read only parameter used to get the STS index of the UWB session \n
                                                        This parameter is applicable only for the CCC Device (Controller) and is ignored for the Vehicle (Controlee)
                                                    */

    // Additional configuration applicable only for Aliro session
    UCI_APP_ALIRO_MAC_MODE                  = 0xA9,	/*!< This parameter is used to configure-
                                                        - 1. The number of active ranging rounds in a RANGING_DURATION.
                                                        - 2. Offset between two active ranging rounds in a RANGING_DURATION
                                                    */
        // Additional configuration applicable only for Aliro session
    UCI_APP_ALIRO_FINAL_DATA2_FLAG          = 0xAA,	/*!< Set this to 1 only when Apple Aliro Final Data2 is present.*/

    /* 0x13,0x18,0x19,0x1D,0x20,0x21,0x36-0x9F for RFU */
    /* 0xA0 - 0xDF for Vendor Specific use */
    /* 0xE0 - 0xE2 for extension IDs */
    /* 0xE3 - 0xFF for Vendor Specific ID space */
    UCI_APP_FILTER_CONFIG                   = 0xF0, /*!< This parameter is used to configure the filter for ranging result report, and it is applicable to both Controller and Controlee. */
    UCI_APP_TX_POWER_LEVEL_CONFIG           = 0xF2, /*!< This parameter is used to configure the Tx power level for the session. */
    UCI_APP_RX_ANTENNA_MODE                 = 0xF3, /*!< This parameter is used to configure the Rx antenna mode for the session @ref enum uci_rx_ant_mode_e */
} uci_app_cfg_tag_e;

/**
 * @brief   Device type, @ref UCI_APP_DEVICE_TYPE
 */
typedef enum {
    DEV_TYPE_CONTROLEE      = 0x00,     /*!< A FiRa Device that utilizes the ranging features as configured via Control Message from the Controller */
    DEV_TYPE_CONTROLLER     = 0x01,     /*!< A FiRa Device that defines and controls the ranging features by sending Control Message (CM) */
    DEV_TYPE_CCC_CONTROLLER = 0xA0,     /*!< Device(cell phone or key fobo) in CCC */
    DEV_TYPE_CCC_CONTROLEE  = 0xA1,     /*!< Vehicle in CCC */
} uci_dev_type_e;

/**
 * @brief   Ranging mode, @ref UCI_APP_RANGING_ROUND_USAGE
 */
typedef enum {
    OWR_UL_TDOA         = 0x00,     /*!< One Way Ranging UL-TDoA */
    SS_TWR_DEFER        = 0x01,     /*!< SS-TWR with Deferred Mode */
    DS_TWR_DEFER        = 0x02,     /*!< DS-TWR with Deferred Mode */
    SS_TWR_NON_DEFER    = 0x03,     /*!< SS-TWR with Nondeferred Mode */
    DS_TWR_NON_DEFER    = 0x04,     /*!< DS-TWR with Nondeferred Mode */
    OWR_DL_TDOA         = 0x05,     /*!< One Way Ranging DL-TdoA */
    OWR_AOA             = 0x06,     /*!< OWR for AoA Measurement */
    ESS_TWR_NON_DEFER   = 0x07,     /*!< eSS-TWR with Nondeferred Mode for Contention-based ranging */
    ADS_TWR_NON_DEFER   = 0x08,     /*!< aDS-TWR Non-deferred Mode for Contention-based ranging */
    DATA_XFER           = 0x09,     /*!< Data transfer mode */
    HYBRID_SCHEDULING   = 0x0A,     /*!< Hybrid Scheduling mode */
} uci_rr_usage_e;

/**
 * @brief   STS mode, @ref UCI_APP_STS_CONFIG
 * @note    This parameter indicates how system shall generate the STS
 */
typedef enum {
    STS_STATIC                  = 0x00,     /*!< Static, incremented for each slot, reset to 0 for each ranging cycle */
    STS_DYNAMIC                 = 0x01,     /*!< Dynamic, incrementing for each slot */
    STS_DYNAMIC_SUB_SESS_KEY    = 0x02,     /*!< Dynamic, associated with each responder's sub_session Key */
    STS_PROV                    = 0x03,     /*!< Provisioned STS */
    STS_PROV_SUB_SESS_KEY       = 0x04,     /*!< Provisioned STS for Responder specific Sub-session Key */
} uci_sts_cfg_e;

/**
 * @brief   Ranging scheme, @ref UCI_APP_MULTI_NODE_MODE
 */
typedef enum {
    ONE_TO_ONE        = 0x00,     /*!< Single device to Single device */
    ONE_TO_MANY       = 0x01,     /*!< One to Many */
} uci_multi_node_mode_e;

/**
 * @brief   Channel number, @ref UCI_APP_CHANNEL_NUMBER
 */
typedef enum {
    UWB_CHANNEL_5   = 5,    /*!< 6489.6, 499.2 */
    UWB_CHANNEL_6   = 6,    /*!< 6988.8, 499.2 */
    UWB_CHANNEL_8   = 8,    /*!< 7488.0, 499.2 */
    UWB_CHANNEL_9   = 9,    /*!< 7987.2, 499.2 */
    UWB_CHANNEL_10  = 10,   /*!< 8486.4, 499.2 */
    UWB_CHANNEL_12  = 12,   /*!< 8985.6, 499.2 */
    UWB_CHANNEL_13  = 13,   /*!< 9484.8, 499.2 */
    UWB_CHANNEL_14  = 14,   /*!< 9984.0, 499.2 */
} uci_channel_e;

/**
 * @brief   FCS type, @ref UCI_APP_MAC_FCS_TYPE
 * @note    CRC type in MAC footer can be
 */
typedef enum {
    FCS_CRC_16      = 0x00,     /*!< CRC 16 */
    FCS_CRC_32      = 0x01,     /*!< CRC 32 */
} uci_fcs_type_e;

/**
 * @brief   Ranging Control, @ref UCI_APP_RANGING_ROUND_CONTROL
 * @note    This parameter is used to tell the UWBS which messages will be included in a Ranging Round\n
 *          The parameter is a bit map with the following definition
 */
typedef enum {
    /* Below bits are applicable when @ref UCI_APP_SCHEDULE_MODE is set to 0x01 (Time scheduled ranging) */
    SCHED_RRRM_IN_RDML          = 0x01,     /*!< If set to 1 (default), a Controller shall schedule an RRRM in the RDML */
    SCHED_CM_IN_BAND            = 0x02,     /*!< Always set to 1(Controller shall send a CM in-band and a Controlee shall expect a CM inband) */
    CFG_RCP_IN_NON_DEFER_TWR    = 0x04,     /*!< If set to 0 (default), RCP is included in Ranging Round \n
                                                If set to 1, RCP is excluded in Ranging Round, means CM is piggybacked with the RIM \n
                                                This bit shall be set to 0 if STS_CONFIG equals any value other than 0x00 (Static STS)
                                            */
    SCHED_MRM_FROM_RESPONDER    = 0x80,     /*!< If set to 0 (default), the Controller shall schedule the MRM to be sent from the Initiator to the Responder(s) in the RDML \n
                                                If set to 1, the Controller shall schedule the MRM to be sent from the Responder(s) to the Initiator in the RDML
                                            */

    /* Below bits are applicable when @ref UCI_APP_SCHEDULE_MODE is set to 0x00 (Contention-based ranging) */
    CB_SCHED_CM_IN_BAND         = 0x02,     /*!< Controller shall send a CM in-band and a Controlee shall expect a CM in-band */
    CB_SCHED_RCP_IN_RR          = 0x04,     /*!< RCP is excluded in Ranging Round */
    CB_SCHED_MRP                = 0x40,     /*!< If set to 0, MRP is not present (default) \n
                                                If set to 1, MRP is present This bit is applicable when RANGING_ROUND_USAGE is set to DS-TWR with Nondeferred Mode or aDSTWR with Non-deferred Mode
                                            */
} uci_rr_ctrl_e;

/**
 * @brief AOA function control, @ref UCI_APP_AOA_RESULT_REQ
 */
typedef enum {
    AOA_REQ_DISABLE         = 0x00,     /*!< AoA results are disabled */
    AOA_REQ_ENABLE          = 0x01,     /*!< AoA results are enabled(default), return all the AoA type supported by the device */
    AOA_REQ_AZIMUTH         = 0x02,     /*!< Only AoA Azimuth is enabled */
    AOA_REQ_ELEVATION       = 0x03,     /*!< Only AoA Elevation is enabled */
} uci_aoa_req_e;

/**
 * @brief   session info notification control, @ref UCI_APP_SESSION_INFO_NTF_CONFIG
 */
typedef enum {
    SESS_INFO_NTF_DISABLE       = 0x00, /*!< Disable range data */
    SESS_INFO_NTF_ENABLE        = 0x01, /*!< Enable range data */
    SESS_INFO_NTF_INSIDE_RANGE  = 0x02, /*!< Enable range data while inside proximity range */
    SESS_INFO_NTF_INSIDE_AOA    = 0x03, /*!< Enable range data while inside AoA bounds */
    SESS_INFO_NTF_INSIDE_RANGE_AOA
                                = 0x04, /*!< Enable range data while inside AoA bounds as well as proximity range */
    SESS_INFO_NTF_ACROSS_RANGE  = 0x05, /*!< Enable range data only when entering and leaving proximity range */
    SESS_INFO_NTF_ACROSS_AOA    = 0x06, /*!< Enable range data only when entering and leaving AoA bounds */
    SESS_INFO_NTF_ACROSS_RANGE_AOA
                                = 0x07, /*!< Enable range data only when entering and leaving AoA bounds as well as entering and leaving proximity range */
} uci_sess_info_ntf_cfg_e;

/**
 * @brief   device role, @ref UCI_APP_DEVICE_ROLE
 */
typedef enum {
    DEV_ROLE_RESPONDER          = 0x00, /*!< A FiRa Device that responds to the ranging initiation message received from the Initiator */
    DEV_ROLE_INITIATOR          = 0x01, /*!< A FiRa Device that initiates a ranging exchange by sending the first Ranging Frame (RFRAME), the ranging initiation message */
    DEV_ROLE_UT_SYNC_ANCHOR     = 0x02, /*!< UT-Synchronization Anchor */
    DEV_ROLE_UT_ANCHOR          = 0x03, /*!< UT-Anchor */
    DEV_ROLE_UT_TAG             = 0x04, /*!< UT-Tag */
    DEV_ROLE_ADVERTISER         = 0x05, /*!< An Advertiser is a FiRa Device that transmits AoA Measurement Messages */
    DEV_ROLE_OBSERVER           = 0x06, /*!< An Observer is a FiRa Device that receives AoA Measurement Messages and measures AoA for each message */
    DEV_ROLE_DT_ANCHOR          = 0x07, /*!< A FiRa Device that transmits DL-TDoA Messages (DTMs) that may be used by DT-Tags to calculate their locations based on TDoA localization */
    DEV_ROLE_DT_TAG             = 0x08, /*!< A FiRa Device that is capable of estimating its location by using TDoA measurements based on DTMs transmitted by DT-Anchors */
} uci_dev_role_e;

/**
 * @brief   RFRAME type, @ref UCI_APP_RFRAME_CONFIG
 */
typedef enum {
    RFRAME_SP0      = 0,    /*!< Preamble::SFD::PHR::PHY Payload */
    RFRAME_SP1      = 1,    /*!< Preamble::SFD::STS::PHR::PHY Payload */
    RFRAME_RFU      = 2,    /*!< Preamble::SFD::PHR::PHY Payload::STS */
    RFRAME_SP3      = 3,    /*!< Preamble::SFD::STS */
} uci_rframe_type_e;

/**
 * @brief   preamble code index, @ref UCI_APP_PREAMBLE_CODE_INDEX
 */
typedef enum {
    BPRF_PA_CI_9        = 9,    /*!< length 127 ternary code, 1017.63 ns per symbol, suitable channels: 0� 5, 6, 8�, 12� */
    BPRF_PA_CI_10       = 10,   /*!< length 127 ternary code, 1017.63 ns per symbol, suitable channels: 0� 5, 6, 8�, 12� */
    BPRF_PA_CI_11       = 11,   /*!< length 127 ternary code, 1017.63 ns per symbol, suitable channels: 0� 5, 6, 8�, 12� */
    BPRF_PA_CI_12       = 12,   /*!< length 127 ternary code, 1017.63 ns per symbol, suitable channels: 0� 5, 6, 8�, 12� */
    HPRF_PA_CI_25       = 25,   /*!< length 91 ternary code, 729.17 ns per symbol */
    HPRF_PA_CI_26       = 26,   /*!< length 91 ternary code, 729.17 ns per symbol */
    HPRF_PA_CI_27       = 27,   /*!< length 91 ternary code, 729.17 ns per symbol */
    HPRF_PA_CI_28       = 28,   /*!< length 91 ternary code, 729.17 ns per symbol */
    HPRF_PA_CI_29       = 29,   /*!< length 91 ternary code, 729.17 ns per symbol */
    HPRF_PA_CI_30       = 30,   /*!< length 91 ternary code, 729.17 ns per symbol */
    HPRF_PA_CI_31       = 31,   /*!< length 91 ternary code, 729.17 ns per symbol */
    HPRF_PA_CI_32       = 32,   /*!< length 91 ternary code, 729.17 ns per symbol */
} uci_pa_ci_e;

/**
 * @brief   SFD type, @ref UCI_APP_SFD_ID
 * @note    Identifier for Start of Frame Delimiter (SFD) sequence
 */
typedef enum {
    BPRF_SFD_0      = 0,    /*!< SFD #0 for BPRF mode, length 8 */
    BPRF_SFD_2      = 2,    /*!< SFD #2 for BPRF mode, length 8 */
    HPRF_SFD_1      = 1,    /*!< SFD #1 for HPRF mode, length 4 */
    HPRF_SFD_2      = 2,    /*!< SFD #2 for HPRF mode, length 8 */
    HPRF_SFD_3      = 3,    /*!< SFD #3 for HPRF mode, length 16 */
    HPRF_SFD_4      = 4,    /*!< SFD #4 for HPRF mode, length 32 */
} uci_sfd_id_e;

/**
 * @brief   PSDU data rate, @ref UCI_APP_PSDU_DATA_RATE
 * @note    This value configures the data rate for PHY service Data Unit (PSDU)
 */
typedef enum {
    PSDU_DR_6M8     = 0x00,     /*!< 6.8Mbps, K = 3 */
    PSDU_DR_7M8     = 0x01,     /*!< 7.8Mbps, K = 7 */
    PSDU_DR_27M2    = 0x02,     /*!< 27.2Mbps, K = 3 */
    PSDU_DR_31M2    = 0x03,     /*!< 31.2Mbps, K = 7 */
    PSDU_DR_850K    = 0x04,     /*!< 850Kbps, K = 3 */
} uci_psdu_dr_e;

/**
 * @brief   PSR symbol length, @ref UCI_APP_PREAMBLE_DURATION
 */
typedef enum {
    PSR_SYMBOLS_32      = 0x00, /*!< 32 symbols */
    PSR_SYMBOLS_64      = 0x01, /*!< 64 symbols */
} uci_pa_dur_e;

/**
 * @brief   link layer mode, @ref UCI_APP_LINK_LAYER_MODE
 */
typedef enum {
    LLM_BYPASS      = 0x00, /*!< the UL responsible for error handling */
    LLM_CL_CO       = 0x01, /*!< Connection-less or Connection-Oriented */
} uci_ll_mode_e;

/**
 * @brief   Ranging timing structure, @ref UCI_APP_RANGING_TIME_STRUCT
 */
typedef enum {
    BLOCK_BASED         = 0x01,     /*!< Block Based Scheduling */
} uci_rng_time_stru_e;

/**
 * @brief   PRF mode, @ref UCI_APP_PRF_MODE
 * @note    This parameter is used to configure the mean Pulse Repetition Frequency (PRF)
 */
typedef enum {
    BPRF_PRF_62M4       = 0x00,     /*!< 62.4 MHz PRF. BPRF mode  */
    HPRF_PRF_124M8      = 0x01,     /*!< 124.8 MHz PRF. HPRF mode */
    HPRF_PRF_249M6      = 0x02,     /*!< 249.6 MHz PRF. HPRF mode with data rate 27.2Mbps and 31.2Mbps */
} uci_prf_mode_e;

/**
 * @brief   Ranging scheduling mode, @ref UCI_APP_SCHEDULE_MODE
 * @note    This parameter is used to set the Multinode Ranging Type
 */
typedef enum {
    CONTENTION_BASED    = 0x00,     /*!< Contention-based ranging */
    TIME_SCHEDULE       = 0x01,     /*!< Time scheduled ranging */
    HYBRID_BASED        = 0x02,     /*!< Hybrid-based ranging */
} uci_sche_mode_e;

/**
 * @brief   MAC Addr mode, @ref UCI_APP_MAC_ADDRESS_MODE
 */
typedef enum {
    MAC_2BYTES_MHR_2BYTES   = 0x00, /*!< MAC address is 2 bytes and 2 bytes to be used in MAC header */
    MAC_8BYTES_MHR_2BYTES   = 0x01, /*!< MAC address is 8 bytes and 2 bytes to be used in MAC header */
    MAC_8BYTES_MHR_8BYTES   = 0x02, /*!< MAC address is 8 bytes and 8 bytes to be used in MAC header */
} uci_mac_addr_mode_e;

/**
 * @brief   STS segments, @ref UCI_APP_NUMBER_OF_STS_SEGMENTS
 * @note    Number of STS segments in the frame
 */
typedef enum {
    STS_SEGMENTS_NO         = 0x00, /*!< No STS Segments in case of non-STS frames */
    STS_SEGMENTS_1          = 0x01, /*!< 1 STS Segment */
    STS_SEGMENTS_2          = 0x02, /*!< 2 STS Segments (HPRF only) */
    STS_SEGMENTS_3          = 0x03, /*!< 3 STS Segments (HPRF only) */
    STS_SEGMENTS_4          = 0x04, /*!< 4 STS Segments (HPRF only) */
} uci_sts_segs_e;

/**
 * @brief   hopping mode, @ref UCI_APP_HOPPING_MODE
 * @note    This parameter is used to enable/disable the hopping
 */
typedef enum {
    HOP_MODE_DISABLE        = 0x00, /*!< Hopping disable */
    HOP_MODE_ENABLE         = 0x01, /*!< Hopping enable */

    // followings are applicable for CCC extension
    HOP_MODE_CCC_CONT_AES_SEQ
                            = 0xA0, /*!< CCC continuous Hopping mode with AES-based hopping sequence */
    HOP_MODE_CCC_CONT_DEF_SEQ
                            = 0xA1, /*!< CCC continuous hopping mode with default hopping sequence */
    HOP_MODE_CCC_ADAP_AES_SEQ
                            = 0xA2, /*!< CCC adaptive hopping mode with AES based hopping sequence */
    HOP_MODE_CCC_ADAP_DEF_SEQ
                            = 0xA3, /*!< CCC adaptive hopping mode with default hopping sequence */
    HOP_MODE_ALIRO_CONT_DEF_SEQ
                            = 0xA1, /*!< Aliro continuous hopping mode with default hopping sequence */
    HOP_MODE_ALIRO_ADAP_DEF_SEQ
                            = 0xA3, /*!< Aliro adaptive hopping mode with default hopping sequence */
} uci_hop_mode_e;

/**
 * @brief   Ranging Result Report for RRRM or MRM, @ref UCI_APP_RESULT_REPORT_CONFIG
 */
typedef enum {
    TOF_RPT             = 0x01,     /*!< ToF report */
    AOA_AZIMUTH_RPT     = 0x02,     /*!< AoA azimuth report */
    AOA_ELEVATION_RPT   = 0x04,     /*!< AoA elevation report */
    AOA_FOM_RPT         = 0x08,     /*!< AoA FoM report */
} uci_rr_rpt_cfg_e;

/**
 * @brief   PHR datarate, @ref UCI_APP_BPRF_PHR_DATA_RATE
 * @note    This is only applicable for PRF_MODE = 0 (BPRF)
 */
typedef enum {
    BPRF_PHR_DR_850K    = 0x00,     /*!< PHR data rate in 850K */
    BPRF_PHR_DR_6M8     = 0x01,     /*!< PHR data rate in 6.8M */
} uci_bprf_phr_dr_e;

/**
 * @brief   STS symbol length, @ref UCI_APP_STS_LENGTH
 */
typedef enum {
    STS_LENGTH_32       = 0x00,     /*!< 32 symbols in an STS segment */
    STS_LENGTH_64       = 0x01,     /*!< 64 symbols in an STS segment */
    STS_LENGTH_128      = 0x02,     /*!< 128 symbols in an STS segment */
} uci_sts_length_e;

/**
 * @brief   UL_TDoA device ID, @ref UCI_APP_UL_TDOA_DEVICE_ID
 */
typedef enum {
    UT_ID_ABSENCE       = 0x00,     /*!< UL-TDoA Device ID shall not be included in UTMs */
    UT_ID_16_BIT        = 0x01,     /*!< 16-bit UL-TDoA Device ID */
    UT_ID_32_BIT        = 0x02,     /*!< 32-bit UL-TDoA Device ID */
    UT_ID_64_BIT        = 0x03,     /*!< 64-bit UL-TDoA Device ID */
} uci_ut_dev_id_len_e;

/**
 * @brief   UL-TDoA Tx timestamp, @ref UCI_APP_UL_TDOA_TX_TIMESTAMP
 */
typedef enum {
    UT_TX_TS_ABSENCE    = 0x00,     /*!< TX timestamp shall not be included in UTMs */
    UT_TX_TS_40_BIT     = 0x01,     /*!< 40-bit TX timestamp shall be included */
    UT_TX_TS_64_BIT     = 0x02,     /*!< 64-bit TX timestamp shall be included */
} uci_ut_tx_ts_e;

/**
 * @brief   DL-TDoA ranging method, @ref UCI_APP_DL_TDOA_RANGING_METHOD
 */
typedef enum {
    DT_RANGING_SS_TWR   = 0x00,     /*!< SS-TWR message exchange */
    DT_RANGING_DS_TWR   = 0x01,     /*!< DS-TWR message exchange */
} uci_dt_rng_meth_e;

/**
 * @brief   DL-TDoA Tx timestamp config, @ref UCI_APP_DL_TDOA_TX_TIMESTAMP_CONF
 */
typedef enum {
    DT_TX_TS_BASE_LOCAL     = 0x00, /*!< include TX timestamp in local time base */
    DT_TX_TS_BASE_INIT      = 0x01, /*!< include TX timestamp in common time base of the Initiator DT-Anchor of the corresponding ranging round */
    DT_TX_TS_40_BIT         = 0x00, /*!< 40-bit TX timestamp */
    DT_TX_TS_64_BIT         = 0x02, /*!< 64-bit TX timestamp */
    DT_TX_TS_INTRACLUSTER   = 0x00, /*!< include TX timestamp in intracluster common time base */
    DT_TX_TS_SUPERCLUSTER   = 0x08, /*!< include TX timestamps in supercluster common time base */
} uci_dt_tx_ts_cfg_e;

/**
 * @brief   session reference time base, @ref UCI_APP_SESSION_TIME_BASE
 */
typedef enum {
    REF_TIME_BASE_DISABLE           = 0x00, /*< disable Reference time base feature */
    REF_TIME_BASE_ENABLE            = 0x01, /*< enable Reference time base feature */
    IDLE_SESS_IF_REF_SESS_IDLE      = 0x00, /*< stop the session(s) when reference session is not in SESSION_STATE_ACTIVE  */
    ACTIVE_SESS_IF_REF_SESS_IDLE    = 0x02, /*< continue the session(s) when reference session is not in SESSION_STATE_ACTIVE  */
    KEEP_SYNC_IF_REF_SESS_RESTART   = 0x00, /*!< do not Resync time grid if reference session get active again */
    RESYNC_IF_REF_SESS_RESTART      = 0x04, /*!< Resync time grid if reference session get active again */
} uci_sess_ref_tb_e;

/**
 * @brief   secure ranging NEFA level, @ref UCI_APP_SECURE_RANGING_NEFA_LEVEL
 */
typedef enum {
    SEC_NEFA_LEVEL_LOOSE    = 0x00, /*!< NEFA <= 1.0 */
    SEC_NEFA_LEVEL_LOW      = 0x01, /*!< NEFA <= 2-10 */
    SEC_NEFA_LEVEL_MEDIUM   = 0x02, /*!< NEFA <= 2-20 */
    SEC_NEFA_LEVEL_HIGH     = 0x03, /*!< NEFA <= 2-48 */
} uci_sec_nefa_level_e;

/**
 * @brief   application data endpoint, @ref UCI_APP_APPLICATION_DATA_ENDPOINT
 */
typedef enum {
    NON_SEC_EP_2_HOST       = 0x00, /*!< Non-secure endpoint to Host*/
    NON_SEC_EP_2_SC         = 0x01, /*!< Non-secure endpoint to secure component */
    SEC_EP_2_HOST           = 0x00, /*!< Secure endpoint to Host */
    SEC_EP_2_SC             = 0x10, /*!< Secure endpoint to secure component */
} uci_sess_data_endp_e;

/**
 * @brief   AoA measurement NTF period, @ref UCI_APP_OWR_AOA_MEASUREMENT_NTF_PERIOD
 */
typedef enum {
    EVERY_RCVD_ADV_FRAME    = 0x00, /*!< SESSION_INFO_NTF sent for every received OWR Advertisement frame */
    ONCE_MIN_FRAMES_PER_RR  = 0x01, /*!< SESSION_INFO_NTF is sent once after MIN_FRAMES_PER_RR number of AoA measurements are aggregated */
} uci_aoa_meas_ntf_prd_e;

/**
 * @brief report type of DL-TDoA Ranging Measurement Result, @ref UCI_APP_DL_TDOA_MEASUREMENT_NTF_V2
 */
typedef enum {
    DT_MEAS_NTF_V1          = 0x00, /*!< @ref uci_meas_t::dl_tdoa_v1 */
    DT_MEAS_NTF_V2          = 0x01, /*!< @ref uci_meas_t::dl_tdoa_v2 */
} uci_dt_meas_ntf_v_e;

/**
 * @brief   Possible Pulseshape combinations, @ref UCI_APP_CCC_PULSESHAPE_COMBO
 * @note    The upper 4 bits represent the Initiator and the lower 4 bits represent the Responder \n
 *          pulsehape 0: Symmetrical Root-Raised-Cosine Pulse \n
 *          pulseshape 1: Precursor-Free Pulse \n
 *          pulseshape 2: A special case within pulseshape 1
 */
typedef enum {
    PULSESHAPE_COMBO_00     = 0x00,     /*!< pulseshape 0 for initiator and pulseshape 0 for reponder */
    PULSESHAPE_COMBO_01     = 0x01,     /*!< pulseshape 0 for initiator and pulseshape 1 for reponder */
    PULSESHAPE_COMBO_02     = 0x02,     /*!< pulseshape 0 for initiator and pulseshape 2 for reponder */
    PULSESHAPE_COMBO_10     = 0x10,     /*!< pulseshape 1 for initiator and pulseshape 0 for reponder */
    PULSESHAPE_COMBO_11     = 0x11,     /*!< pulseshape 1 for initiator and pulseshape 1 for reponder */
    PULSESHAPE_COMBO_12     = 0x12,     /*!< pulseshape 1 for initiator and pulseshape 2 for reponder */
    PULSESHAPE_COMBO_20     = 0x20,     /*!< pulseshape 2 for initiator and pulseshape 0 for reponder */
    PULSESHAPE_COMBO_21     = 0x21,     /*!< pulseshape 2 for initiator and pulseshape 1 for reponder */
    PULSESHAPE_COMBO_22     = 0x22,     /*!< pulseshape 2 for initiator and pulseshape 2 for reponder */
} uci_ccc_ps_combo_e;

/**
 * @brief  Aliro MAC mode, @ref UCI_APP_ALIRO_MAC_MODE
 * 
 */
typedef enum {
    MAC_MODE_ONE_ACTIVE_ROUND = 0x00,               /*!< One active ranging round, no offset */
    MAC_MODE_TWO_ACTIVE_ROUNDS_ONE_OFFSET   = 0x41, /*!< Two active ranging rounds, one ranging round offset */
    MAC_MODE_TWO_ACTIVE_ROUNDS_TWO_OFFSET   = 0x42, /*!< Two active ranging rounds, two ranging rounds offset */
    MAC_MODE_TWO_ACTIVE_ROUNDS_THREE_OFFSET = 0x43, /*!< Two active ranging rounds, three ranging rounds offset */
    MAC_MODE_TWO_ACTIVE_ROUNDS_FOUR_OFFSET  = 0x44, /*!< Two active ranging rounds, four ranging rounds offset */
    MAC_MODE_TWO_ACTIVE_ROUNDS_FIVE_OFFSET  = 0x45, /*!< Two active ranging rounds, five ranging rounds offset */
    MAC_MODE_TWO_ACTIVE_ROUNDS_SIX_OFFSET   = 0x46, /*!< Two active ranging rounds, six ranging rounds offset */
} uci_aliro_mac_mode_e;

/**
 * @brief  Rx antenna mode, @ref UCI_APP_RX_ANTENNA_MODE
 * @note   This parameter is used to configure the Rx antenna mode for the session.
 */
typedef enum {
    RX_4PORTS_ANT_3_0_1_2 = 0xF3,
    RX_4PORTS_ANT_2_3_0_1 = 0xF2,
    RX_4PORTS_ANT_3_0_1   = 0xE3,
    RX_4PORTS_ANT_2_0_1   = 0xE2,
    RX_3PORTS_ANT_3_0_1   = 0xA3,
    RX_3PORTS_ANT_2_3_0   = 0xA2,
    RX_3PORTS_ANT_1_2_3   = 0xA1,
    RX_3PORTS_ANT_0_1_2   = 0xA0,
    RX_2PORTS_ANT_3_0     = 0x53,
    RX_2PORTS_ANT_2_3     = 0x52,
    RX_2PORTS_ANT_1_2     = 0x51,
    RX_1PORT_ANT_3        = 0x03,
    RX_1PORT_ANT_2        = 0x02,
    RX_1PORT_ANT_1        = 0x01,
    RX_1PORT_ANT_0        = 0x00,
} uci_rx_ant_mode_e;

#ifdef __cplusplus
}
#endif

#endif // _UCI_TYPES_SESSION_CFG_H_

/** @} */
