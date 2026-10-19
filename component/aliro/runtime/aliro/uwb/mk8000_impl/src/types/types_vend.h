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
 * @file    types_vend.h
 * @brief   Impl the data types defined by MKSemi
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uci_types
 * @{
 */

#ifndef _UCI_TYPES_VENDOR_H_
#define _UCI_TYPES_VENDOR_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Vendor Configuration Parameters
 */
typedef enum {
    /* vendor */
    UCI_APP_VENDOR_ASSIGNED_TAG_0XF1        = 0xF1, /*!< Place holder */
    UCI_APP_VENDOR_TX_POWER_LEVEL           = 0xF2, /*!< Tx power level, not dBm */
    UCI_APP_VENDOR_RX_ANT_ID                = 0xF3, /*!< Rx antenna id, 0 ~ 3 */
    UCI_APP_VENDOR_ASSIGNED_TAG_0XF4        = 0xF4, /*!< Place holder */
    UCI_APP_VENDOR_ASSIGNED_TAG_0XF5        = 0xF5, /*!< Place holder */
    UCI_APP_VENDOR_ASSIGNED_TAG_0XF6        = 0xF6, /*!< Place holder */
    UCI_APP_VENDOR_UWB_RADAR_PARAM          = 0xF7, /*!< UWB radar param */
} uci_vend_cfg_tag_e;

/**
 * @brief   Data received from peer device
 */
typedef struct {
    uint16_t        bytes;          /*!< Data length in bytes */
    uint8_t const   *data;          /*!< Data received from peer device */
} uci_vend_user_data_ntf_t;

/**
 * @brief   Debug CSI notification
 */
typedef struct {
    uint32_t    handle;         /*!< session handle */
    uint32_t    sts_idx;        /*!< STS index of Final */
    uint16_t    status;         /*!< Raning status, 0 mesan successed */
    uint16_t    block_idx;      /*!< Block index of this ranging block */
    uint16_t    round_idx;      /*!< Round index of this ranging block */
    uint16_t    dist;           /*!< centimeter */
    float       azi;            /*!< degree in [-180, 180] */
    uint8_t     rng_fom;        /*!< FoM of distance */
    uint8_t     azi_fom;        /*!< FoM of azimuth */
    uint8_t     antenna;        /*!< Antenna mask used to trx for this ranging round */

    /**
     * details of different RFRAMEs in the same ranging round
     */
    struct frame {
        int8_t      rssi;           /*!< RSSI, in dBm */
        int8_t      snr;            /*!< SNR, in dB */
        uint8_t     rf_gain;        /*!< RF gain */
        uint8_t     bb_gain;        /*!< BB gain */
        uint16_t    bd_cnt;         /*!< BD count */
        uint16_t    sfd_cnt;        /*!< SFD count */
        int32_t     freq_offset;    /*!< Frequency deviation related to transmitter */
        uint32_t    channel_power;  /*!< Channel power */
        uint32_t    noise_power;    /*!< Noise power */
        int16_t     main_tap_power; /*!< Main tap power */
        int16_t     first_tap_power;/*!< First tap power */
        int16_t     fap_delta;      /*!< UNKNOWN */
        uint8_t     main_tap;       /*!< Main tap index */
        uint8_t     first_tap;      /*!< First tap index */
        int16_t     sts_fap_delta;  /*!< UNKNOWN */
        uint8_t     sts_main_tap;   /*!< Main tap index of STS */
        uint8_t     sts_first_tap;  /*!< First tap index of STS */
        uint16_t    error_code;     /*!< Error code, 0 means successed */
        uint8_t     nlos;           /*!< non Line of Sight */
        uint8_t     fom;            /*!< Figure of merit */
        int8_t const (*preamble)[256];
                                    /*!< preamble */
        float       sts[11];        /*!< STS */
    } frame[4];
} uci_vend_debug_csi_ntf_t;

/**
 * @brief   Radar raw data
 */
typedef struct {
    uint32_t        handle;     /*!< Session handle */
    uint16_t        bytes;      /*!< Data lenght in bytes */
    uint8_t const   *data;      /*!< Data received from peer device */
} uci_vend_radar_rdata_ntf_t;

/**
 * @brief   The return code of set user data command
 */
typedef struct {
    uint8_t     code;
} uci_vend_set_data_t;

/**
 * @brief   Bootloader version
 */
typedef struct {
    uint8_t     ver[4];
} uci_vend_bl_ver_t;

/**
 * @brief   Application version
 */
typedef struct {
    uint8_t     major;
    uint8_t     mid;
    uint8_t     minor;
    uint8_t     rev;
} uci_vend_app_ver_t;

/**
 * @brief   NVM payload
 */
typedef struct {
    uint16_t        len;
    uint8_t const   *data;
} uci_vend_nvm_t;

/**
 * @brief   Write NVM parameter
 */
typedef struct {
    uint16_t    tag;
    uint16_t    len;
    uint8_t     data[0];
} uci_vend_nvm_wr_t;

/**
 * @brief   uwb data transfer write response
 */
typedef struct {
    uint32_t    count;
} uci_vend_dxfer_wr_t;

/**
 * @brief   uwb switch rf response
 */
typedef struct {
    uint8_t    status;
} uci_vend_switch_rf_t;

/**
 * @brief   uwb data transfer notify
 */
typedef struct {
    uint16_t        len;
    uint8_t const   *data;
} uci_vend_dxfer_ntf_t;

#ifdef __cplusplus
}
#endif

#endif // _UCI_TYPES_VENDOR_H_

/** @} */
