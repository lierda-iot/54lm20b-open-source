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
 * @file    types_sess_ctrl.h
 * @brief   Impl the data types used to control the sessions
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uci_types
 * @{
 */

#ifndef _UCI_TYPES_SESSION_CTRL_H_
#define _UCI_TYPES_SESSION_CTRL_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Ranging measurement type
 */
typedef enum {
    UCI_MEAS_UL_TDOA        = 0x00,     /*!< UL-TDoA Ranging Measurement (OWR ULTDoA) */
    UCI_MEAS_TWR            = 0x01,     /*!< Two-Way Ranging Measurement (SS-TWR, DS-TWR) */
    UCI_MEAS_DL_TDOA_V1     = 0x02,     /*!< DL-TDoA Ranging Measurement v1 (OWR DL-TDoA) */
    UCI_MEAS_AOA            = 0x03,     /*!< OWR for AoA Measurement */
    UCI_MEAS_CCC_CNTRLR     = 0x04,     /*!< CCC Controller(Device) */
    UCI_MEAS_CCC_CNTRLEE    = 0x05,     /*!< CCC Controlee(Vehicle) */
    UCI_MEAS_DL_TDOA_V2     = 0x06,     /*!< DL-TDoA Ranging Measurement_ v2 (OWR DL-TDoA) */
    UCI_MEAS_ALIRO_CNTRLR   = 0x07,     /*!< Aliro Controller Ranging Measurement */
    UCI_MEAS_ALIRO_CNTRLEE  = 0x08,     /*!< Aliro Controlee Ranging Measurement */
    UCI_MEAS_VEN_ALIRO_CNTRLEE
                            = 0xC0,     /*!< Aliro Controlee Vendor Ranging Measurement */
} uci_meas_type_e;

/**
 * @brief   Ranging Measurement Result
 */
typedef union {
    /**
     * OWR-UL- TDoA Measurement
     */
    struct ul_tdoa {
        uint8_t     mac[8];             /*!< MAC */
        uint8_t     status;             /*!< Ranging status of this UWBS, @ref uci_stat_e */
        uint8_t     frame;              /*!< Blink UTM or synchronization UTM */
        uint8_t     nlos;               /*!< Indicates if the ranging measurement was in Line of sight or nonline of sight */
        float       azi;                /*!< degree in [-180.0, 180.0] */
        uint8_t     azi_fom;            /*!< FoM of azimuth */
        float       elev;               /*!< degree in [-90.0, 90.0] */
        uint8_t     elev_fom;           /*!< FoM of elevation */
        uint32_t    frame_num;          /*!< Number received in the payload of the Blink UTM */
        uint64_t    rx_ts;              /*!< Local RX timestamp of the received UWB RFRAME, ~15.65ps */
        uint8_t     dev_id_len;         /*!< length of device id */
        uint8_t const *dev_id;          /*!< UL-TDoA Device ID of the sender of the received UTM */
        uint64_t    tx_ts;              /*!< TX timestamp of the UWB RFRAME as listed in the Blink UTM */
    } ul_tdoa;

    /**
     * ranging data of FiRa defined Two-Way Ranging (SS-TWR, DS-TWR)
     */
    struct twr {
        uint8_t     mac[8];             /*!< MAC */
        uint8_t     status;             /*!< Ranging status of this UWBS, @ref uci_stat_e */
        uint8_t     nlos;               /*!< true of false */
        int16_t     dist;               /*!< distance in centimeter */
        float       azi;                /*!< degree in [-180.0, 180.0] */
        uint8_t     azi_fom;            /*!< FoM of azimuth */
        float       elev;               /*!< degree in [-90.0, 90.0] */
        uint8_t     elev_fom;           /*!< FoM of elevation */
        float       dst_azi;            /*!< degree in [-180.0, 180.0] */
        uint8_t     dst_azi_fom;        /*!< FoM of destination azimuth */
        float       dst_elev;           /*!< degree in [-90.0, 90.0] */
        uint8_t     dst_elev_fom;       /*!< FoM of destination elevation */
        uint8_t     slot_idx;           /*!< Ranging slot index in a ranging round */
        float       rssi;               /*!< in dBm, 0 means rssi is not available */
    } twr;

    /**
     * DL-TDoA Ranging Measurement v1
     */
    struct dl_tdoa_v1 {
        uint8_t     mac[8];             /*!< MAC */
        uint8_t     status;             /*!< Ranging status of this UWBS, @ref uci_stat_e */
        uint8_t     msg_type;           /*!< Message type of the packet received that is associated to the current DL-TDoA Measurement Result   \n
                                            0x00 = Poll DTM   \n
                                            0x01 = Response DTM   \n
                                            0x02 = Final DTM   \n
                                            0x03-0xFF = RFU   \n
                                        */
        uint16_t    block_idx;          /*!< Block index of the current ranging block */
        uint8_t     round_idx;          /*!< Round index of the current ranging round */
        uint8_t     nlos;               /*!< Indicates if the ranging measurement was in Line of sight or nonline of sight */
        float       azi;                /*!< degree in [-180.0, 180.0] */
        uint8_t     azi_fom;            /*!< FoM of azimuth */
        float       elev;               /*!< degree in [-90.0, 90.0] */
        uint8_t     elev_fom;           /*!< FoM of elevation */
        float       rssi;               /*!< in dBm, 0 means rssi is not available */
        uint64_t    tx_ts;              /*!< Message transmission timestamp as reported by the DT-Anchors in the payload of the Poll DTM, Response DTM, and Final DTM. ~15.65 ps */
        uint64_t    rx_ts;              /*!< Local reception timestamp of the received message associated with the current DL-TDoA Measurement Result. ~15.65 ps */
        uint16_t    anch_cfo;           /*!< Report Clock Frequency Offset (CFO) of a Responder DT-Anchor with respect to the Initiator DT-Anchor of the ranging round (in ppm units) */
        uint16_t    cfo;                /*!< Locally measured clock frequency offset in ppm units with respect to the DT-Anchor that sent the message */
        uint32_t    init_reply_time;    /*!< Reported by the Initiator DT-Anchor in the Reply Time List of the Final DTM. ~15.65 ps */
        uint32_t    resp_reply_time;    /*!< Reported by the Responder DT-Anchor(s) in the Responder Reply Time field of the Response DTM. ~15.65 ps */
        uint16_t    init_resp_tof;      /*!< ToF between the Responder DT-Anchor and the Initiator DTAnchor of the ranging round. ~15.65 ps */
        uci_dt_anch_loca_v1_t
                    anch_loca;          /*!< Type-dependent Anchor Location information */
        uint16_t    active_rr_num;      /*!< Number of the active ranging round indexes */
        uint8_t const *active_rr;       /*!< Active ranging round indexes */
    } dl_tdoa_v1;

    struct aoa {
        uint8_t     mac[8];             /*!< MAC */
        uint8_t     status;             /*!< Ranging status of this UWBS, @ref uci_stat_e */
        uint8_t     nlos;               /*!< true of false */
        uint8_t     frame_seq;          /*!< Sequence number as received in MHR */
        uint16_t    block_idx;          /*!< Block Index number as received in the OWR message from the Advertiser */
        float       azi;                /*!< degree in [-180.0, 180.0] */
        uint8_t     azi_fom;            /*!< FoM of azimuth */
        float       elev;               /*!< degree in [-90.0, 90.0] */
        uint8_t     elev_fom;           /*!< FoM of elevation */
    } aoa;

    /**
     * ranging data of CCC Controller (Device)
     */
    struct ccc_cntrlr {
        uint8_t     status;         /*!< Ranging Status of each responder, @ref uci_stat_e \n
                                        If status field is other than @ref STATUS_OK, then all other values except Slot Index shall be ignored
                                    */
        uint8_t     slot_idx;       /*!< Slot index of the responder. In case of a failure, this field indicates the slot number within the ranging round where the failure has occurred */
        uint16_t    rr_idx;         /*!< Next ranging round index */
        uint32_t    sts_idx;        /*!< STS Index of the final frame */
    } ccc_cntrlr;

    /**
     * ranging data of CCC Controlee (Vehicle)
     */
    struct ccc_cntrlee {
        uint8_t     status;         /*!< Ranging status of this controlee, @ref uci_stat_e \n
                                        If status field is other than @ref STATUS_OK or @ref STATUS_OK_NEGATIVE_DISTANCE_REPORT, then all other values except Slot Index shall be ignored
                                    */
        uint8_t     slot_idx;       /*!< In case of a failure, this field indicates the slot number within the ranging round where the failure has occurred */
        uint16_t    rr_idx;         /*!< Next ranging round index */
        uint32_t    sts_idx;        /*!< STS Index of the final data message */
        uint16_t    dist;           /*!< Distance in centimeters. If UWBS is unable to calculate distance, then this field is set to 0xFFFF */
        uint8_t     anch_fom;       /*!< Ranging timestamp uncertainty of controlee */
        uint8_t     init_fom;       /*!< Ranging timestamp uncertainty of controller */
    } ccc_cntrlee;

    struct dl_tdoa_v2 {
        uint16_t    meas_size;          /*!< Size of one DL-TDoA Ranging Measurement */
        uint8_t     mac[8];             /*!< MAC */
        uint8_t     status;             /*!< Ranging status of this UWBS, @ref uci_stat_e */
        uint8_t     msg_type;           /*!< Message type of the packet received that is associated to the current DL-TDoA Measurement Result   \n
                                            0x00 = Poll DTM   \n
                                            0x01 = Response DTM   \n
                                            0x02 = Final DTM   \n
                                            0x03-0xFF = RFU   \n
                                        */
        uint16_t    block_idx;          /*!< Block index of the current ranging block */
        uint8_t     round_idx;          /*!< Round index of the current ranging round */
        uint8_t     nlos;               /*!< Indicates if the ranging measurement was in Line of sight or nonline of sight */
        float       azi;                /*!< degree in [-180.0, 180.0] */
        uint8_t     azi_fom;            /*!< FoM of azimuth */
        float       elev;               /*!< degree in [-90.0, 90.0] */
        uint8_t     elev_fom;           /*!< FoM of elevation */
        float       rssi;               /*!< in dBm, 0 means rssi is not available */
        uint16_t    anch_cfo;           /*!< Report Clock Frequency Offset (CFO) of a Responder DT-Anchor with respect to the Initiator DT-Anchor of the ranging round (in ppm units) */
        uint16_t    cfo;                /*!< Locally measured clock frequency offset in ppm units with respect to the DT-Anchor that sent the message */
        uint32_t    init_reply_time;    /*!< Reported by the Initiator DT-Anchor in the Reply Time List of the Final DTM. ~15.65 ps */
        uint32_t    resp_reply_time;    /*!< Reported by the Responder DT-Anchor(s) in the Responder Reply Time field of the Response DTM. ~15.65 ps */
        uint16_t    init_resp_tof;      /*!< ToF between the Responder DT-Anchor and the Initiator DTAnchor of the ranging round. ~15.65 ps */
        uint64_t    rx_ts;              /*!< Local reception timestamp of the received message associated with the current DL-TDoA Measurement Result */
        uint32_t    msg_ctrl;           /*!< Message Control    \n
                                            b0: TX timestamp type (local vs. common time) obtained from payload of the received DTM    \n
                                                0b0 = TX timestamp in local time base (cannot be used for localization)    \n
                                                0b1 = TX timestamp in common time base    \n
                                            b1: Active Ranging Rounds Length and Active Ranging Rounds presence    \n
                                                0b0 = Not present    \n
                                                0b1 = Present    \n
                                            b2: Anchor Location Length and Anchor Location fields presence    \n
                                                0b0 = Not Present    \n
                                                0b1 = Present    \n
                                            b3: TX timestamp common time base type and Supercluster ID field presence obtained from payload of the received DTM    \n
                                                0b0 = TX timestamp in intra-cluster common time base (intra-cluster synchronized) Supercluster ID field not present    \n
                                                0b1 = TX timestamp in super-cluster common time base (cross-cluster synchronized)Supercluster ID field present    \n
                                                Supercluster common timebase is valid for Initiator DT-Anchors using the same Supercluster ID    \n
                                            b4-31: RFU    \n
                                        */
        uint64_t    tx_ts;              /*!< Message transmission timestamp as reported by the DT-Anchors in the payload of the Poll DTM, Response DTM, and Final DTM */
        uint16_t    active_rr_num;      /*!< Number of the active ranging round indexes */
        uint8_t const *active_rr;       /*!< Active ranging round indexes */
        uci_dt_anch_loca_v2_t
                    anch_loca;          /*!< Type-dependent Anchor Location information */
        uint8_t     supercluster_id;    /*!< Supercluster identification field */
    } dl_tdoa_v2;

    /**
     * Aliro Controller Ranging Measurement
     */
    struct aliro_cntrlr {
        uint8_t     status;             /*!< Ranging status of this UWBS, @ref uci_stat_e */
        uint8_t     slot_idx;           /*!< Slot index of the responder */
        uint16_t    rr_idx;             /*!< Next Ranging Round Index */
        uint32_t    sts_idx;            /*!< STS index of the final frame */
        uint8_t     active_rr;          /*!< Indicates the first or the second active Ranging Round in which the measurement is performed */
    } aliro_cntrlr;

    /**
     * Aliro Controlee Ranging Measurement
     */
    struct aliro_cntrlee {
        uint8_t     status;             /*!< Ranging status of this UWBS, @ref uci_stat_e */
        uint8_t     slot_idx;           /*!< Slot index of the responder */
        uint16_t    rr_idx;             /*!< Next Ranging Round Index */
        uint32_t    sts_idx;            /*!< STS index of the final frame */
        uint16_t    dist;               /*!< Distance in centimeters. If UWBS is unable to calculate distance, then this field is set to 0xFFFF */
        uint8_t     anch_fom;           /*!< Ranging timestamp uncertainty of controlee */
        uint8_t     init_fom;           /*!< Ranging timestamp uncertainty of controller */
        uint8_t     active_rr;          /*!< Indicates the first or the second active Ranging Round in which the measurement is performed */
        /*AOA Enable*/
        float       azi;                /*!< degree in [-180.0, 180.0] */
        uint8_t     azi_fom;            /*!< FoM of azimuth */
        float       elev;               /*!< degree in [-90.0, 90.0] */
        uint8_t     elev_fom;           /*!< FoM of elevation */
    } aliro_cntrlee;
} uci_meas_t;

/**
 * @brief   Session info notification
 */
typedef struct {
    uint32_t        handle;         /*!< Session handle */
    uint32_t        seq_num;        /*!< Ranging round count */
    uint32_t        intvl;          /*!< Current ranging interval, ms */
    uci_meas_type_e meas_type;      /*!< Ranging measurement type */
    uint8_t         addr_mode;      /*!< MAC addr mode, 0 short address, 1 extended address */
    uint32_t        hus_prim_sess;  /*!< Session ID of the HUS Primary Session, and this field is applicable if Session Type is apart of Hybrid UWB Session \n
                                        otherwise it should be zero
                                    */
    uint8_t         meas_num;       /*!< Number of ranging results */
    uci_meas_t const *meas;         /*!< Ranging data */
} uci_sess_info_ntf_t;

/**
 * @brief   Number of ranging counts of specified session
 */
typedef struct {
    uint32_t    count;
} uci_sess_rng_cnt_t;

/**
 * @brief   Descript for every UCI Data Packet received to inform the Host if a further UCI Data Packet can be accepted or not
 */
typedef struct {
    uint32_t    conn_id;        /*!< Connection Identifier */
    uint8_t     avail;          /*!< Credit Availability */
} uci_sess_dcredit_ntf_t;

/**
 * @brief   Status of every transmission of the Application Data
 */
typedef struct {
    uint32_t    conn_id;        /*!< Connection Identifier */
    uint16_t    data_seq;       /*!< The Data Sequence Number identifying the UCI Data Message this NTF is for */
    uint8_t     status;         /*!< @ref uci_sess_dxfer_stat_e */
    uint8_t     tx_count;       /*!< the number of times Application Data with the same UCI Sequence Number has been transmitted over the UWB radio channel */
} uci_sess_dxfer_stat_ntf_t;

/**
 * @brief   Role Change in Time Scheduled TWR
 */
typedef struct {
    uint32_t    handle;         /*!< Session handle */
    uint8_t     new_role;       /*!< 0 for Initiator and 1 for Responder */
} uci_sess_role_chg_ntf_t;

/**
 * @brief   Maximum transmit and receive SDU Size
 */
typedef enum {
    MAX_SDU_BYTES_64        = 0,
    MAX_SDU_BYTES_128       = 1,
    MAX_SDU_BYTES_192       = 2,
    MAX_SDU_BYTES_256       = 3,
    MAX_SDU_BYTES_384       = 4,
    MAX_SDU_BYTES_512       = 5,
    MAX_SDU_BYTES_760       = 6,
    MAX_SDU_BYTES_1024      = 7,
    MAX_SDU_BYTES_1536      = 8,
    MAX_SDU_BYTES_2048      = 9,
    MAX_SDU_BYTES_4096      = 10,
    MAX_SDU_BYTES_8192      = 11,
    MAX_SDU_BYTES_16384     = 12,
    MAX_SDU_BYTES_32768     = 13,
} uci_max_sdu_e;

/**
 * @brief   Status code of Logical link creation
 */
typedef enum {
    LOGICAL_LINK_ACCEPTED       = 0x00,     /*!< Link with specified parameters accepted */
    LOGICAL_LINK_REJECTED       = 0x01,     /*!< Link could not be established for given parameters */
    LOGICAL_CO_LINK_CONNECTED   = 0x02,     /*!< successful CO Link with remote device established */
    LOGICAL_LINK_ERROR          = 0x03,     /*!< unsuccessful link creation with remote device */
} uci_ll_crt_stat_e;

/**
 * @brief   Status code of Logical Link UWBS close event
 */
typedef enum {
    LOGICAL_UWBS_REMOTE         = 0x00,     /*!< Remote device terminated logical link */
    LOGICAL_UWBS_TIME_OUT       = 0x01,     /*!< Logical link was inactive longer then link time out */
    LOGICAL_UWBS_TRANSMISSION_ERROR
                                = 0x02,     /*!< Logical link termination because of unrecoverable errors */
    LOGICAL_UWBS_SECURE_COMPONENT
                                = 0x03,     /*!< Logical link termination by Secure component */
    LOGICAL_UWBS_UNKNOWN_REASON = 0x04,     /*!< UNKNOWN_REASON */
    LOGICAL_UWBS_HOST_INITIATED = 0x05,     /*!< Host initiated */
} uci_ll_uwbs_cls_code_e;


/**
 * @brief   Response of Logical Link Creation
 */
typedef struct {
    uint32_t        conn_id;    /*!< Identifier specific for the created link */
} uci_sess_crt_ll_t;

/**
 * @brief   Notification of Logical Link creation
 */
typedef struct {
    uint32_t        conn_id;    /*!< Identifier specific for the created link */
    uint8_t         status;     /*!< @ref uci_ll_crt_stat_e */
    uint8_t         msdu_exist; /*!< Indicate the MAX SDU SIZE exist or not */
    uci_max_sdu_e   msdu_tx;    /*!< MAX Tx SDU size */
    uci_max_sdu_e   msdu_rx;    /*!< MAX Rx SDU size */
} uci_sess_crt_ll_ntf_t;

/**
 * @brief   Create Logical Link UWBS
 */
typedef struct {
    uint32_t            handle;     /*!< Session identifier of the Data Transfer session or phase for which this Logical Link is created */
    uint32_t            conn_id;    /*!< Identifier specific for the created link */
    uci_llm_sel_e       llm_sel;    /*!< Link Layer Mode */
    uint8_t             source[8];  /*!< Logical destination address of the Controller of the Logical Link */
    uint8_t             msdu_exist; /*!< Indicate the MAX SDU SIZE exist or not */
    uci_max_sdu_e       msdu_tx;    /*!< MAX Tx SDU size */
    uci_max_sdu_e       msdu_rx;    /*!< MAX Rx SDU size */
} uci_sess_ll_uwbs_crt_ntf_t;

/**
 * @brief   Close Logical Link UWBS
 */
typedef struct {
    uint32_t            conn_id;    /*!< Identifier specific for the created link */
    uint8_t             status;     /*!< @ref uci_ll_uwbs_cls_code_e */
} uci_sess_ll_uwbs_cls_ntf_t;

/**
 * @brief   Parameters of a Logical Link
 */
typedef struct {
    uint8_t     status;         /*!< @ref uci_stat_e */
    uint16_t    ctrl_field;     /*!< Controls the fields following */
    uint16_t    max_ll_sdu;     /*!< Maximum LL SDU size */
    uint16_t    max_ll_pdu;     /*!< Maximum LL PDU size */
    uint8_t     tx_win;         /*!< Transmit Window Size */
    uint8_t     rx_win;         /*!< Receive Window Size */
    uint8_t     max_rep_cnt;    /*!< Maximum repetation count */
    uint8_t     link_to;        /*!< Link timeout */
    uint8_t     port;           /*!< Dst or Src */
} uci_sess_ll_param_t;

#ifdef __cplusplus
}
#endif

#endif // _UCI_TYPES_SESSION_CTRL_H_

/** @} */
