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
 * @file    types_core.h
 * @brief   Impl the data types for UCI Core Messages
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uci_types
 * @{
 */

#ifndef _UCI_TYPES_CORE_H_
#define _UCI_TYPES_CORE_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Device Configuration Parameters
 */
typedef enum {
    DEV_DEVICE_STATE    = 0x00,     /*!< Device State, read only, @ref uci_dev_state_e */
    DEV_LOW_POWER_MODE  = 0x01,     /*!< Enable/disable the low power mode, @ref uci_ops_sw_e */

    /* 0x02 0x09F for RFU */
    /* 0xA0 - 0xDF for Reserved for Vendor specific */
    /* 0xE0 - 0xE2 for extension of IDs */
    /* 0xE3 - 0xFF for Vendor Specific use */
} uci_dev_cfg_tag_e;

/**
 * @brief   UWBS Status
 */
typedef enum {
    /* 0x00 RFU */
    DEV_STATE_READY         = 0x01,     /*!< UWBS is initialized and ready for UWB session */
    DEV_STATE_ACTIVE        = 0x02,     /*!< UWBS is busy with UWB session */

    /* 0x03 - 0xFE for RFU */
    DEV_STATE_UNKNOWN       = 0xFE,     /*!< This is a proprietary code */
    DEV_STATE_ERROR         = 0xFF,     /*!< Error occurred within the UWBS */
} uci_dev_state_e;

/**
 * @brief   Device Capability Parameters
 */
typedef enum {
    DEV_CAPS_MAX_DATA_MESSAGE_SIZE          = 0x00, /*!< Maximum size of UCI Data Messages the UWBS can receive */
    DEV_CAPS_MAX_DATA_PACKET_PAYLOAD_SIZE   = 0x01, /*!< Maximum UCI Data Packet Payload Size the UWBS can send or receive */
    DEV_CAPS_FIRA_PHY_VERSION_RANGE         = 0x02, /*!< FiRa PHY version range supported */
    DEV_CAPS_FIRA_MAC_VERSION_RANGE         = 0x03, /*!< FiRa MAC version range supported */
    DEV_CAPS_DEVICE_TYPES                   = 0x04, /*!< Device type supported, @ref uci_dev_type_e */
    DEV_CAPS_DEVICE_ROLES                   = 0x05, /*!< Device roles supported, @ref uci_dev_role_e */
    DEV_CAPS_RANGING_ROUND_USAGE            = 0x06, /*!< Ranging methods supported, @ref uci_rr_usage_e */
    DEV_CAPS_STS_CONFIG                     = 0x07, /*!< STS configuration types supported, @ref uci_sts_cfg_e */
    DEV_CAPS_MULTI_NODE_MODE                = 0x08, /*!< Multi node mode supported, @ref uci_multi_node_mode_e */
    DEV_CAPS_RANGING_TIME_STRUCT            = 0x09, /*!< Ranging time struct supported, @ref uci_rng_time_stru_e */
    DEV_CAPS_SCHEDULE_MODE                  = 0x0A, /*!< Schedule mode supported, @ref uci_sche_mode_e */
    DEV_CAPS_HOPPING_MODE                   = 0x0B, /*!< Preference of hopping, @ref uci_hop_mode_e */
    DEV_CAPS_BLOCK_STRIDING                 = 0x0C, /*!< Preference of Block Striding */
    DEV_CAPS_UWB_INITIATION_TIME            = 0x0D, /*!< Support set uwb initiation time or not, @ref UCI_APP_UWB_INITIATION_TIME */
    DEV_CAPS_CHANNELS                       = 0x0E, /*!< Channels supported */
    DEV_CAPS_RFRAME_CONFIG                  = 0x0F, /*!< RFRAME types supported */
    DEV_CAPS_CC_CONSTRAINT_LENGTH           = 0x10, /*!< Specifies the constraint length of the convolutional code preferred */
    DEV_CAPS_BPRF_PARAMETER_SETS            = 0x11, /*!< BPRF parameters sets supported */
    DEV_CAPS_HPRF_PARAMETER_SETS            = 0x12, /*!< HPRF parameters sets supported */
    DEV_CAPS_AOA_SUPPORT                    = 0x13, /*!< AoA features supported */
    DEV_CAPS_EXTENDED_MAC_ADDRESS           = 0x14, /*!< Support EXT Mac address or not */
    DEV_CAPS_SUSPEND_RANGING_SUPPORT        = 0x15, /*!< Support suspended ranging or not */
    DEV_CAPS_SESSION_KEY_LENGTH             = 0x16, /*!< Support 256 bits key or not */
    DEV_CAPS_DT_ANCHOR_MAX_ACTIVE_RR        = 0x17, /*!< Maximum number of active ranging rounds supported by the device when acting as DT-Anchor */
    DEV_CAPS_DT_TAG_MAX_ACTIVE_RR           = 0x18, /*!< Maximum number of active ranging rounds supported by the device when acting as DT-Tag */
    DEV_CAPS_DT_TAG_BLOCK_SKIPPING          = 0x19, /*!< Support block skipping or not */
    DEV_CAPS_PSDU_LENGTH_SUPPORT            = 0x1A, /*!< Support PSDU length lists */
    DEV_CAPS_LL_CAPABILITY_PARAM            = 0x1B, /*!< Support Link Layler parameters */
    DEV_CAPS_BYPASS_LOGICAL_LINK_MODE_SUPPORT
                                            = 0x1C, /*!< Support Bypass Logical Link Mode */
    DEV_CAPS_MIN_SLOT_DURATION_SUPPORT      = 0x1D, /*!< Min slot duration supported by the UWBS. Unsigned integer in the unit of RSTU */
    DEV_CAPS_FIRA_LL_VERSION                = 0x1E, /*!< Support FiRa Link Layer version */

    /* CCC extention */
    DEV_CAPS_CCC_SLOT_BITMASK               = 0xA0, /*!< Bitmap of supported values of Slot durations */
    DEV_CAPS_CCC_SYNC_CODE_INDEX_BITMASK    = 0xA1, /*!< Bitmap of SYNC code indices that can be used, @ref uci_pa_ci_e */
    DEV_CAPS_CCC_HOPPING_CONFIG_BITMASK     = 0xA2, /*!< Bitmask for supported hopping modes and sequences, @ref uci_hop_mode_e */
    DEV_CAPS_CCC_CHANNEL_BITMASK            = 0xA3, /*!< Bitmap of supported UWB channels for CCC, @ref uci_channel_e */
    DEV_CAPS_CCC_SUPPORTED_PROTOCOL_VERSION = 0xA4, /*!< A list a supported protocol version */
    DEV_CAPS_CCC_SUPPORTED_UWB_CONFIG_ID    = 0xA5, /*!< A list of supported UWB configurations */
    DEV_CAPS_CCC_SUPPORTED_PULSESHAPE_COMBO = 0xA6, /*!< A list of supported PulseShape combinations, @ref uci_ccc_ps_combo_e */
    DEV_CAPS_CCC_MINIMUM_RAN_MULTIPLIER     = 0xA7, /*!< Minimum RAN multiplier supported */
    DEV_CAPS_ALIRO_SUPPORTED_MAC_MODES      = 0xAC, /*!< Aliro Support of MAC modes */
    DEV_CAPS_ALIRO_SUPPORTED_PROTOCOL_VERSION
                                            = 0xAD, /*!< Aliro List a supported protocol version */
    /* Vendor specific 0xE3-0xFF */
    DEV_CAPS_VENDOR_SUPPORTES_MAX_SESSION_NUMBER
                                            = 0xE3, /*!< Vendor specific parameter to indicate the maximum number of sessions supported by the device, 
                                                         which can be used by the host to decide how many sessions to create */

} uci_dev_caps_tag_e;

/**
 * @brief   Device status
 */
typedef struct {
    uint8_t state;              /*!< @ref uci_dev_state_e */
} uci_dev_stat_ntf_t;

/**
 * @brief   device information
 */
typedef struct {
    uint8_t uci_major_ver;      /*!< UCI Version major part */
    uint8_t uci_minor_ver;      /*!< UCI Version minor part */
    uint8_t mac_major_ver;      /*!< MAC Version major part */
    uint8_t mac_minor_ver;      /*!< MAC Version minor part */
    uint8_t phy_major_ver;      /*!< PHY Version major part */
    uint8_t phy_minor_ver;      /*!< PHY Version minor part */
    uint8_t ucie_major_ver;     /*!< UCI Extension Version major part */
    uint8_t ucie_minor_ver;     /*!< UCI Extension Version minor part */
    uint8_t vnd_info_len;       /*!< Vendor Specific Information Length */
    uint8_t const   *vnd_info;  /*!< Vendor Specific Information */
} uci_dev_info_t;

/**
 * @brief   Device capability parameters
 */
typedef struct {
    uint8_t     num;                        /*!< Number of Capability Parameters */
    uint16_t    max_msg_size;               /*!< @ref DEV_CAPS_MAX_DATA_MESSAGE_SIZE */
    uint16_t    max_pkt_size;               /*!< @ref DEV_CAPS_MAX_DATA_PACKET_PAYLOAD_SIZE */
    uint16_t    phy_ver_range[2];           /*!< @ref DEV_CAPS_FIRA_PHY_VERSION_RANGE \n
                                                Index 0 represent Lower Range \n
                                                    Octet [0] = Major version \n
                                                    Octet [1] = Minor and Maintenance \n
                                                Index 1 represent Higher Range \n
                                                    Octet [0] = Major version \n
                                                    Octet [1] = Minor and Maintenance
                                            */
    uint16_t    mac_ver_range[2];           /*!< @ref DEV_CAPS_FIRA_MAC_VERSION_RANGE \n
                                                Index 0 represent  Lower Range \n
                                                    Octet [0] = Major version \n
                                                    Octet [1] = Minor and Maintenance \n
                                                Index 1 represent  Higher Range \n
                                                    Octet [0] = Major version \n
                                                    Octet [1] = Minor and Maintenance
                                            */
    uint8_t     dev_types;                  /*!< @ref DEV_CAPS_DEVICE_TYPES \n
                                                b0 = Controller \n
                                                b1 = Controlee \n
                                                b2 = CCC Controller \n
                                                b3 = CCC Controlee \n
                                                b4 = Aliro User Device \n
                                                b5 = Aliro Reader \n
                                                0b0 Not supported \n
                                                0b1 supported
                                            */
    uint16_t    dev_roles;                  /*!< @ref DEV_CAPS_DEVICE_ROLES \n
                                                b0 = Responder \n
                                                b1 = Initiator \n
                                                b2 = UT-Synchronization Anchor \n
                                                b3 = UT-Anchor \n
                                                b4 = UT-Tag \n
                                                b5 = Advertiser \n
                                                b6 = Observer \n
                                                b7 = DT-Anchor \n
                                                b8 = DT-Tag
                                            */
    uint16_t    rr_usage;                   /*!< @ref DEV_CAPS_RANGING_ROUND_USAGE \n
                                                b0 = OWR UL-TDoA \n
                                                b1 = SS-TWR with Deferred Mode \n
                                                b2 = DS-TWR with Deferred Mode \n
                                                b3 = SS-TWR with Non-deferred Mode \n
                                                b4 = DS-TWR with Non-deferred Mode \n
                                                b5 = OWR DL-TdoA \n
                                                b6 = OWR for AoA Measurement \n
                                                b7 = eSS-TWR with Non-deferred Mode for Contention-based ranging \n
                                                b8 = aDS-TWR for Contention-based ranging \n
                                                b9 = Data Transfer Mode \n
                                                b10 = CCC Deferred DS-TWR \n
                                                b11 = Aliro Deferred DS-TWR
                                            */
    uint8_t     sts_cfg;                    /*!< @ref DEV_CAPS_STS_CONFIG \n
                                                b0 = Static STS \n
                                                b1 = Dynamic STS  \n
                                                b2 = Dynamic STS for Responder Specific Sub-Session Key \n
                                                b3 = Provisioned STS \n
                                                b4 = Provisioned STS for Responder Specific Sub-Session Key
                                            */
    uint8_t     multi_node_mode;            /*!< @ref DEV_CAPS_MULTI_NODE_MODE \n
                                                b0 = O2O \n
                                                b1 = O2M
                                            */
    uint8_t     rng_time_struct;            /*!< @ref DEV_CAPS_RANGING_TIME_STRUCT \n
                                                b1 = Block Based Scheduling
                                            */
    uint8_t     sche_mode;                  /*!< @ref DEV_CAPS_SCHEDULE_MODE \n
                                                b0 = Contention based ranging \n
                                                b1 = Time scheduled ranging \n
                                                b2 = Hybrid-based ranging
                                            */
    uint8_t     hop_mode;                   /*!< @ref DEV_CAPS_HOPPING_MODE \n
                                                b0 = Preference of hopping
                                            */
    uint8_t     block_striding;             /*!< @ref DEV_CAPS_BLOCK_STRIDING \n
                                                b0 = Preference of Block Striding
                                            */
    uint8_t     uwb_init_time;              /*!< @ref DEV_CAPS_UWB_INITIATION_TIME \n
                                                0x00 = Not supported \n
                                                0x01 = supported
                                            */
    uint8_t     channels;                   /*!< @ref DEV_CAPS_CHANNELS \n
                                                b0 = Channel 5 \n
                                                b1 = Channel 6 \n
                                                b2 = Channel 8 \n
                                                b3 = Channel 9 \n
                                                b4 = Channel 10 \n
                                                b5 = Channel 12 \n
                                                b6 = Channel 13 \n
                                                b7 = Channel 14
                                            */
    uint8_t     rframe_cfg;                 /*!< @ref DEV_CAPS_RFRAME_CONFIG \n
                                                b0 = SP0 \n
                                                b1 = SP1 \n
                                                b2 = SP2 \n
                                                b3 = SP3
                                            */
    uint8_t     cc_cstrs_len;               /*!< @ref DEV_CAPS_CC_CONSTRAINT_LENGTH \n
                                                b0 = (K=3) \n
                                                b1 = (K=7)
                                            */
    uint8_t     bprf_param_sets;            /*!< @ref DEV_CAPS_BPRF_PARAMETER_SETS \n
                                                b0 = BPRF Set 1 \n
                                                . \n
                                                . \n
                                                . \n
                                                b5 = BPRF Set 6
                                            */
    uint8_t     hprf_param_sets[5];         /*!< @ref DEV_CAPS_HPRF_PARAMETER_SETS \n
                                                Octet [0] \n
                                                    b0 = HPRF Set 1 \n
                                                    . \n
                                                    . \n
                                                    . \n
                                                    b7 = HPRF Set 8 \n
                                                Octet [1] \n
                                                    b0 = HPRF Set 9 \n
                                                    . \n
                                                    . \n
                                                    . \n
                                                    b7 = HPRF Set 16 \n
                                                Octet [2] \n
                                                    b0 = HPRF Set 17 \n
                                                    . \n
                                                    . \n
                                                    . \n
                                                    b7 = HPRF Set 24 \n
                                                Octet [3] \n
                                                    b0 = HPRF Set 25 \n
                                                    . \n
                                                    . \n
                                                    . \n
                                                    b7 = HPRF Set 32 \n
                                                Octet [4]
                                                    b0 = HPRF Set 33 \n
                                                    b1 = HPRF Set 34 \n
                                                    b2 = HPRF Set 35
                                            */
    uint8_t     aoa_supt;                   /*!< @ref DEV_CAPS_AOA_SUPPORT \n
                                                b0 = Azimuth AoA -90° to 90° \n
                                                b1 = Azimuth AoA -180° to 180° \n
                                                b2 = Elevation AoA \n
                                                b3 = AoA FoM
                                            */
    uint8_t     ext_mac_addr;               /*!< @ref DEV_CAPS_EXTENDED_MAC_ADDRESS \n
                                                0x00 = Extended MAC address is not supported \n
                                                0x01 = Extended MAC address is supported
                                            */
    uint8_t     susp_rng_supt;              /*!< @ref DEV_CAPS_SUSPEND_RANGING_SUPPORT \n
                                                0b0: Suspend Ranging is not supported \n
                                                0b1: Suspend Ranging is supported
                                            */
    uint8_t     sess_key_len;               /*!< @ref DEV_CAPS_SESSION_KEY_LENGTH \n
                                                b0 = 256 bits key length for Dynamic STS \n
                                                b1 = 256 bits key length for Provisioned STS
                                            */
    uint8_t     dt_anch_max_active_rr;      /*!< @ref DEV_CAPS_DT_ANCHOR_MAX_ACTIVE_RR \n
                                                Values can range from 0 to 255 \n
                                                A zero value means that the device does not support the DT-Anchor device role
                                            */
    uint8_t     dt_tag_max_active_rr;       /*!< @ref DEV_CAPS_DT_TAG_MAX_ACTIVE_RR \n
                                                Values can range from 0 to 255 \n
                                                A zero value means that the device does not support the DT-Tag device role
                                            */
    uint8_t     dt_tag_block_skipping;      /*!< @ref DEV_CAPS_DT_TAG_BLOCK_SKIPPING \n
                                                0x00 = Block skipping is not supported \n
                                                0x01 = Block skipping is supported
                                            */
    uint8_t     psdu_len_supt;              /*!< @ref DEV_CAPS_PSDU_LENGTH_SUPPORT \n
                                                b0 = 2047 \n
                                                b1 = 4095
                                            */
    uint16_t    ll_caps;                    /*!< @ref DEV_CAPS_LL_CAPABILITY_PARAM \n
                                                b0 = LL feature support \n
                                                b1 = LL Aggregated Frame support \n
                                                b2 = Secure Endpoint support \n
                                                b3 = Non Secure Endpoint support \n
                                                b7-b4 = RFU \n
                                                b11-b8: Maximum number of Logical Links supported in UWBS \n
                                                b15-b12: Maximum number of Logical Links support per session
                                            */
    uint8_t     bypass_llm;                 /*!< Bypass logical link mode   \n
                                                0x00 = Bypass logical link mode not supported   \n
                                                0x01 = Bypass logical link mode supported
                                            */
    uint16_t    min_slot_dur;               /*!< @ref DEV_CAPS_MIN_SLOT_DURATION_SUPPORT */
    uint8_t     fira_ll_ver;                /*!< @ref DEV_CAPS_FIRA_LL_VERSION \n
                                                Supported FiRa Link Layer version \n
                                                b3-b0: encodes Minor version \n
                                                b7-b4: encodes Major version
                                            */

    /* CCC extention */
    uint8_t     ccc_slot_bitmask;           /*!< @ref DEV_CAPS_CCC_SLOT_BITMASK, Each bit indicates supported value of Nchap_per_Slot \n
                                                b0 = 3 \n
                                                b1 = 4 \n
                                                b2 = 6 \n
                                                b3 = 8 \n
                                                b4 = 9 \n
                                                b5 = 12 \n
                                                b6 = 24
                                            */
    uint32_t    ccc_ci_bitmask;             /*!< @ref DEV_CAPS_CCC_SYNC_CODE_INDEX_BITMASK, Each bit indicates supported SYNC code index \n
                                                b0 = 1 \n
                                                b1 = 2 \n
                                                . \n
                                                . \n
                                                . \n
                                                b31 = 32
                                            */
    uint8_t     ccc_hop_cfg_bitmask;        /*!< @ref DEV_CAPS_CCC_HOPPING_CONFIG_BITMASK \n
                                                b0 = AES based hopping sequence \n
                                                b1 = Default hopping sequence (always set) \n
                                                b2 = Adaptive Hopping mode \n
                                                b3 = Continuous Hopping mode (always set) \n
                                                b4 = No hopping
                                            */
    uint8_t     ccc_channel_bitmask;        /*!< @ref DEV_CAPS_CCC_CHANNEL_BITMASK \n
                                                b0 = Channel 5 \n
                                                b1 = Channel 9
                                            */

    uint8_t     ccc_supt_prot_ver_items;    /*!< Number of versions that this UWBS supproted */
    uint8_t const (*ccc_supt_prot_ver)[2];  /*!< @ref  DEV_CAPS_CCC_SUPPORTED_PROTOCOL_VERSION \n
                                                utilize @ref uint16_decode_le to covert each of item before access them
                                            */

    uint8_t     ccc_supt_cfg_id_items;      /*!< Number of UWB CONFIGURE ID that this UWBS supproted  */
    uint8_t const (*ccc_supt_cfg_id)[2];    /*!< @ref  DEV_CAPS_CCC_SUPPORTED_UWB_CONFIG_ID \n
                                                utilize @ref uint16_decode_le to covert each of item before access them
                                            */

    uint8_t     ccc_supt_ps_combo_items;    /*!< Number of pulsehape combo that this UWBS supproted */
    uint8_t const *ccc_supt_ps_combo;       /*!< @ref DEV_CAPS_CCC_SUPPORTED_PULSESHAPE_COMBO */
    uint8_t     ccc_min_ran_mult;           /*!< @ref DEV_CAPS_CCC_MINIMUM_RAN_MULTIPLIER */
    uint8_t     aliro_supt_mac_modes;       /*!< @ref DEV_CAPS_ALIRO_SUPPORTED_MAC_MODES \n
                                                b0 = 1 active Ranging Round in Ranging Block \n
                                                b1 = 2 active Ranging Rounds in Ranging Block
                                            */
    uint8_t     aliro_supt_prot_ver_items;  /*!< Number of protocol version s that this UWBS supported */
    uint8_t const (*aliro_supt_prot_ver)[2];/*!< @ref  DEV_CAPS_ALIRO_SUPPORTED_PROTOCOL_VERSION \n
                                                utilize @ref uint16_decode_le to covert each of item before access them
                                            */
    uint8_t    vendor_supt_max_sess_num;    /*!< @ref DEV_CAPS_VENDOR_SUPPORTES_MAX_SESSION_NUMBER, \n
                                                 Vendor specific parameter to indicate the maximum number of sessions supported by the device, \n
                                                 which can be used by the host to decide how many sessions to create
                                            */
} uci_dev_caps_t;

/**
 * @brief   General error
 */
typedef struct {
    uint8_t status;             /*!< @ref uci_stat_e */
} uci_ger_err_ntf_t;

/**
 * @brief   Timestamp of UWBS time domain
 */
typedef struct {
    uint64_t    timestamp;      /*!< Microseconds timestamp of UWBS time domain */
} uci_uwbs_ts_t;

#ifdef __cplusplus
}
#endif

#endif // _UCI_TYPES_CORE_H_

/** @} */
