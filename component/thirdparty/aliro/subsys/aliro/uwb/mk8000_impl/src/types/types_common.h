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
 * @file    types_common.h
 * @brief   Impl the data types defined by UCI Spec
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uci_types
 * @{
 */

#ifndef _UCI_TYPES_COMMON_H_
#define _UCI_TYPES_COMMON_H_

#include <stdint.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdbool.h>
#include <float.h>
#include <math.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   convert microsecond into RSTU
 * @param[in]   us microsecond
 * @return  duration in RSTU
 * @note    precision may be lost in some cases
 */
#define UCI_US_TO_RSTU(us)          (uint16_t)(((us) * 1200) / 1000)

/**
 * @brief   convert RSTU into microsecond
 * @param[in]   rstu RSTU
 * @return  duration in microseconds
 * @note    precision may be lost in some cases
 */
#define UCI_RSTU_TO_US(rstu)        (uint16_t)(((rstu) * 1000) / 1200)

/**
 * @brief   convert microsecond into RSTU
 * @param[in]   us microsecond
 * @return  duration in RSTU
 * @note    slower and round version of @ref UCI_US_TO_RSTU
 */
#define UCI_US_TO_RSTU_ROUND(us)     (uint16_t)((((us) * 1200.0) / 1000.0) + 0.5)

/**
 * @brief   convert RSTU into microsecond
 * @param[in]   rstu RSTU
 * @return  duration in microseconds
 * @note    slower and round version of @ref UCI_RSTU_TO_US
 */
#define UCI_RSTU_TO_US_ROUND(rstu)   (uint16_t)((((rstu) * 1000.0) / 1200.0) + 0.5)

#define float_to_q9_7(f)    ((int16_t)roundf((float)(f) * 128))         /*!< Convert a float into Q9.7 */
#define q9_7_to_float(q)    ((float)((q) / 128.0))                      /*!< Convert a Q9.7 into float */

#define float_to_q10_4(f)   ((int16_t)roundf((float)(f) * 16))          /*!< Convert a float into Q10.4 */
#define q10_4_to_float(q)   ((float)((q) / 16.0))                       /*!< Convert a Q10.4 into float */

#define float_to_q12_12(f)  ((int32_t)roundf((float)(f) * 4096))        /*!< Convert a float into Q12.12 */
#define q12_12_to_float(q)  ((float)((q) / 4096.0))                     /*!< Convert a Q12.12 into float */

#define float_to_q9_21(f)   ((int32_t)roundf((float)(f) * 2097152))     /*!< Convert a float into Q9.21 */
#define q9_21_to_float(q)   ((float)((q) / (float)2097152.0))           /*!< Convert a Q9.21 into float */

#define double_to_q9_24(f)  ((int64_t)round((double)(f) * 16777216))    /*!< Convert a double into Q9.24 */
#define q9_24_to_double(q)  ((double)((q) / (double)16777216.0))        /*!< Convert a Q9.24 into double */

#define int32_to_q_28_0(i)  (i)                                         /*!< Convert a int32_t into Q28.0 */
#define q28_0_to_int32(q)   ((int32_t)(q))                              /*!< Convert a Q28.0 into int32_t */

#define int32_to_q_24_0(i)  (i)                                         /*!< Convert a int32_t into Q24.0 */
#define q24_0_to_int32(q)   ((int32_t)(q))                              /*!< Convert a Q24.0 into int32_t */

#define MAX_Q9_7    256     /*!< MAX of Q9.7 */
#define MIN_Q9_7    -256    /*!< MIN of Q9.7 */

#define MAX_Q10_4   512     /*!< MAX of Q10.4 */
#define MIN_Q10_4   -512    /*!< MIN of Q10.4 */

#define MAX_Q12_12  2048    /*!< MAX of Q12.12 */
#define MIN_Q12_12  -2048   /*!< MIN of Q12.12 */

#define MAX_Q9_21   256     /*!< MAX of Q9.21 */
#define MIN_Q9_21   -256    /*!< MIN of Q9.21 */

#define MAX_Q9_24   256     /*!< MAX of Q9.24 */
#define MIN_Q9_24   -256    /*!< MIN of Q9.24 */

#define MAX_Q24_0   8388607    /*!< MAX of Q24.0 */
#define MIN_Q24_0   -8388608   /*!< MIN of Q24.0 */

#define MAX_Q28_0   134217727  /*!< MAX of Q28.0 */
#define MIN_Q28_0   -134217728 /*!< MIN of Q28.0 */

/**
 * @brief   UCI standard error codes
 */
typedef enum {
    /* Generic Status Codes */
    STATUS_OK                               = 0x00, /*!< Success */
    STATUS_REJECTED                         = 0x01, /*!< Intended operation is not supported in the current state */
    STATUS_FAILED                           = 0x02, /*!< Intended operation is failed to complete */
    STATUS_SYNTAX_ERROR                     = 0x03, /*!< UCI packet structure is not per spec */
    STATUS_INVALID_PARAM                    = 0x04, /*!< Config ID is not correct, and it is not present in UWBS */
    STATUS_INVALID_RANGE                    = 0x05, /*!< Config ID is correct, and value is not in proper range */
    STATUS_INVALID_MESSAGE_SIZE             = 0x06, /*!< UCI packet payload size is not as per spec */
    STATUS_UNKNOWN_GID                      = 0x07, /*!< UCI Group ID is not per spec */
    STATUS_UNKNOWN_OID                      = 0x08, /*!< UCI Opcode ID is not per spec */
    STATUS_READ_ONLY                        = 0x09, /*!< Config ID is read-only */
    STATUS_UCI_MESSAGE_RETRY                = 0x0A, /*!< UWBS request retransmission from Host */
    STATUS_UNKNOWN                          = 0x0B, /*!< It is not known whether the intended operation was failed or successful */
    STATUS_NOT_APPLICABLE                   = 0x0C, /*!< The parameter ID is not applicable for the selected operation on the requested session */

    /* UWB Session Specific Status Codes */
    STATUS_ERROR_SESSION_NOT_EXIST          = 0x11, /*!< Session is not existing */
    STATUS_ERROR_SESSION_ACTIVE             = 0x13, /*!< Session is active */
    STATUS_ERROR_MAX_SESSIONS_EXCEEDED      = 0x14, /*!< Max. number of sessions already created */
    STATUS_ERROR_SESSION_NOT_CONFIGURED     = 0x15, /*!< Session is not configured with required app configurations */
    STATUS_ERROR_ACTIVE_SESSIONS_ONGOING    = 0x16, /*!< Sessions are actively running in UWBS */
    STATUS_ERROR_MULTICAST_LIST_FULL        = 0x17, /*!< Indicates when mcast list is full during one to many ranging */
    STATUS_ERROR_SESSION_INVALID_SLOT_ALLOCATION
                                            = 0x18, /*!< slot allocation for phases is notcorrect */
    STATUS_ERROR_SESSION_INVALID_SLOT_DURATION
                                            = 0x19, /*!< Slot duration of the secondary is not integer multiple of the slot duration of primary session */
    STATUS_ERROR_UWB_INITIATION_TIME_TOO_OLD
                                            = 0x1A, /*!< The current UWBS time has gone past the configured UWB_INITIATION_TIME */
    STATUS_OK_NEGATIVE_DISTANCE_REPORT      = 0x1B, /*!< A negative distance was measured */
    STATUS_ERROR_CMT3_SEGMENTATION_NOT_POSSIBLE
                                            = 0x1C, /*!< The Start Slot Index configured for a phase overlaps with a slot used to send a segment of the Control Message Type 3 */
    STATUS_UWBS_LL_UNIT_BUSY                = 0x1D, /*!< the LL Unit of the UWBS is at the moment not ready to accept the creation of a new link */
    STATUS_ERROR_PHASE_DURATION_CHANGE_PROHIBITED
                                            = 0x1E, /*!< The combination of the Start Slot Index and End Slot Index changes the Ranging Phase duration \n
                                                        for a Secondary Session in which key rotation is enabled
                                                    */

    /* UWB Ranging Session Specific Status Codes */
    STATUS_RANGING_TX_FAILED                = 0x20, /*!< Failed to transmit UWB packet */
    STATUS_RANGING_RX_TIMEOUT               = 0x21, /*!< No UWB packet detected by the receiver */
    STATUS_RANGING_RX_PHY_DEC_FAILED        = 0x22, /*!< UWB packet channel decoding error */
    STATUS_RANGING_RX_PHY_TOA_FAILED        = 0x23, /*!< Failed to detect time of arrival of the UWB packet from CIR samples */
    STATUS_RANGING_RX_PHY_STS_FAILED        = 0x24, /*!< UWB packet STS segment mismatch */
    STATUS_RANGING_RX_MAC_DEC_FAILED        = 0x25, /*!< MAC CRC or syntax error */
    STATUS_RANGING_RX_MAC_IE_DEC_FAILED     = 0x26, /*!< IE syntax error */
    STATUS_RANGING_RX_MAC_IE_MISSING        = 0x27, /*!< Expected IE missing in the packet */
    STATUS_ERROR_ROUND_INDEX_NOT_ACTIVATED  = 0x28, /*!< Configured DL-TDoA Ranging Round index could not be activated */
    STATUS_ERROR_NUMBER_OF_ACTIVE_RANGING_ROUNDS_EXCEEDED
                                            = 0x29, /*!< Number of active ranging rounds exceeds the maximum number of ranging rounds supported */
    STATUS_ERROR_DL_TDOA_INVALID_INITIATOR_REPLY_TIME
                                            = 0x2A, /*!< Received DL-TDoA Reply Time List does not contain the Initiator Reply Time associated to the MAC address in RDM List */

    /* CCC Session status codes */
    STATUS_INVALID_RESPONDER_SLOT_INDEX     = 0xA0, /*!< Responder slot index is invalid in the requested configuration */
    STATUS_SLOT_LEN_NOT_SUPPORTED           = 0xA1, /*!< Slot length is not supported in the requested configuration */
    STATUS_INVALID_SLOT_PER_RR              = 0xA2, /*!< Number of slots is invalid in the requested configuration */
    STATUS_INVALID_STS_IDX                  = 0xA3, /*!< STS index is not valid */
    STATUS_RESPONDER_NOT_PARTICIPATING_IN_MEASUREMENT
                                            = 0xA4, /*!< Responder is in the listen only mode. Responder does not send a range frame */

    /* Proprietary Status Codes */
    /* 0x50 - 0xFF for Vendor Specific Status Codes */
    STATUS_OUT_OF_MEMORY                    = 0xFB, /*!< Ran out of memory */
    STATUS_COMM_TIMEOUT                     = 0xFC, /*!< Communication timeout */
    STATUS_PKT_KEY_UNKNOWN                  = 0xFE, /*!< The GID or OID is UNKONWN to this UCI Host */
    STATUS_PKT_NOT_EXPECTED                 = 0xFF, /*!< Received unexpected packet from UWBS. This is may be caused by one of the followings
                                                        - data committed via @ref uh_plat_submit_pkt was not a complete UCI Message. It means that @ref uh_plat_submit_pkt shall not gets called until you really get one
                                                        - data committed via @ref uh_plat_submit_pkt had been changed before parsed(we defer data parsing to @ref uh_easy_loop). Don’t reuse the buffer until we tell you via @ref uh_buf_release
                                                        - UWBS/Host just can't deal with the request that we just issued/received, this is may be a compatible problem
                                                    */
} uci_stat_e;

/**
 * @brief WGS-84 coordinates system
 */
typedef struct {
    double      lat;    /*!< latitude, in degree */
    double      lon;    /*!< longitude, in degree */
    float       alt;    /*!< altitude, in kilometer */
} uci_coord_wgs84_t;

/**
 * @brief WGS-84 coordinates system plus Z-elements
 */
typedef struct {
    double      lat;    /*!< latitude, in degree */
    double      lon;    /*!< longitude, in degree */
    float       alt;    /*!< altitude, in kilometer */
    float       floor;  /*!< floor number \n
                            - NAN indicates an unknown floor number
                            - -INFINITY indicates the anchor’s floor is -8191/16 floors or less (-511.9375m or less)
                            - INFINITY indicates the anchor’s floor is 8191/16 floors or more (511.9375m or more)
                        */
    uint8_t     move;   /*!< If anchor is planned to be moved \n
                            - 0 indicates the anchor location is not expected to change
                            - 1 indicates the anchor location is expected to change
                            - 2 indicates the anchor’s movement patterns are unknown
                        */
    float       abv_floor;
                        /*!< Anchor height above floor, in meter\n
                            - NAN indicates an unknown anchor height above floor
                            - -INFINITY indicates the height of the anchor above the floor is -2048m (rounded to nearest integer) or less
                            - INFINITY indicates the height of the anchor above the floor is 2048m (rounded to nearest integer) or more
                        */
    uint8_t     abv_floor_fom;
                        /*!< Anchor height above floor uncertainty \n
                            - 0 indicates an unknown anchor height above floor uncertainty
                            - 25 or higher are reserved
                        */
} uci_coord_wgs84_z_t;

/**
 * @brief   Relative coordinates system
 */
typedef struct {
    int32_t     x;      /*!< in mm */
    int32_t     y;      /*!< in mm */
    int32_t     z;      /*!< in mm */
} uci_coord_rel_t;

/**
 * @brief   Relative coordinates system plus Z-elements
 */
typedef struct {
    int32_t     x;      /*!< in mm */
    int32_t     y;      /*!< in mm */
    int32_t     z;      /*!< in mm */
    float       floor;  /*!< floor number \n
                            - NAN indicates an unknown floor number
                            - -INFINITY indicates the anchor’s floor is -8191/16 floors or less (-511.9375m or less)
                            - INFINITY indicates the anchor’s floor is 8191/16 floors or more (511.9375m or more)
                        */
    uint8_t     move;   /*!< If anchor is planned to be moved \n
                            - 0 indicates the anchor location is not expected to change
                            - 1 indicates the anchor location is expected to change
                            - 2 indicates the anchor’s movement patterns are unknown
                        */
    float       abv_floor;
                        /*!< Anchor height above floor, in meter\n
                            - NAN indicates an unknown anchor height above floor
                            - -INFINITY indicates the height of the anchor above the floor is -2048m (rounded to nearest integer) or less
                            - INFINITY indicates the height of the anchor above the floor is 2048m (rounded to nearest integer) or more
                        */
    uint8_t     abv_floor_fom;
                        /*!< Anchor height above floor uncertainty \n
                            - 0 indicates an unknown anchor height above floor uncertainty
                            - 25 or higher are reserved
                        */
} uci_coord_rel_z_t;

/**
 * @brief   Coordinate system type
 */
typedef enum {
    COORD_V1_WGS84      = 0x00,     /*!< WGS-84 coordinate system */
    COORD_V1_REL        = 0x01,     /*!< Relative coordinate system */
    COORD_V1_NONE       = 0xFF,     /*!< No coordinate data */
} uci_coord_type_v1_e;

/**
 * @brief   DL-TDoA anchor location V1
 */
typedef struct {
    uci_coord_type_v1_e     type;       /*!< coordinate system type */
    union {
        uci_coord_wgs84_t   wgs84;      /*!< wgs84 coordinate */
        uci_coord_rel_t     rel;        /*!< relative coordinate */
    } u;
} uci_dt_anch_loca_v1_t;

/**
 * @brief   Coordinate system type V2
 */
typedef enum {
    COORD_V2_WGS84      = 0x00,     /*!< WGS-84 coordinate system */
    COORD_V2_REL        = 0x01,     /*!< Relative coordinate system */
    COORD_V2_WGS84_Z    = 0x02,     /*!< WGS-84 coordinate system plus Zelement */
    COORD_V2_REL_Z      = 0x03,     /*!< Relative coordinate system plus Zelement */
    COORD_V2_REL_ZA     = 0x04,     /*!< Relative coordinates system with Z-coordinate gravity aligned */
    COORD_V2_REL_ZA_Z   = 0x05,     /*!< Relative coordinates system with Z-coordinate gravity aligned plus Z-element */
    COORD_V2_NONE       = 0xFF,     /*!< No coordinate data */
} uci_coord_type_v2_e;

/**
 * @brief   DL-TDoA anchor location V1
 */
typedef struct {
    uci_coord_type_v2_e     type;       /*!< coordinate system type */
    union {
        uci_coord_wgs84_t   wgs84;      /*!< wgs84 coordinate */
        uci_coord_wgs84_z_t wgs84_z;    /*!< wgs84 coordinate plus Z-elements */
        uci_coord_rel_t     rel;        /*!< relative coordinate */
        uci_coord_rel_z_t   rel_z;      /*!< relative coordinate plus Z-elements */
    } u;
} uci_dt_anch_loca_v2_t;

/**
 * @brief core/app parameters in TLV format
 */
typedef struct {
    uint16_t        tag;        /*!< Parameter's tag, @ref uci_dev_cfg_tag_e or @ref uci_app_cfg_tag_e */
    uint8_t         len;        /*!< Parameter's length */
    uint8_t const   *value;     /*!< Parameter's value */
} uci_param_tlv_t;

/**
 * @brief result of seting parameters
 */
typedef struct {
    uint16_t    tag;            /*!< Parameter's tag, @ref uci_dev_cfg_tag_e or @ref uci_app_cfg_tag_e */
    uint8_t     status;         /*!< Parameter's status, @ref uci_stat_e */
} uci_param_stat_t;

/**
 * @brief result of geting parameters
 */
typedef struct {
    uint8_t         num;        /*!< Number of parameters */
    uint32_t        len;        /*!< Total bytes of parameters */
    uint8_t const   *tlvs;      /*!< Parameters in TLV format */
} uci_get_params_t;

/**
 * @brief result of seting parameters
 */
typedef struct {
    uint8_t     num;            /*!< Number of parameters */
    uci_param_stat_t
        const   *params;        /*!< Parameters list */
} uci_set_params_t;

/**
 * @brief   Logical Link Layer Mode Selector
 */
typedef enum {
    CONNECTION_LESS_NON_SECURE              = 0x00,     /*!< Connection-less Non-Secure */
    cONNECTION_LESS_SECURE                  = 0x01,     /*!< Connection-less Secure */
    CONNECTION_ORIENTED_NON_SECURE          = 0x02,     /*!< Connection-oriented Non-Secure */
    CONNECTION_ORIENTED_SECURE              = 0x03,     /*!< Connection-oriented Secure */
    CONNECTION_LESS_UWBS_UWBS               = 0x04,     /*!< Connection-less UWBS-UWBS */
    CONNECTION_ORIENTED_UWBS_UWBS           = 0x05,     /*!< Connection-oriented UWBS-UWBS */
} uci_llm_sel_e;

/**
 * @brief UCI operation switches
 */
typedef enum {
    OPS_DISABLE     = 0x00, /*!< disable */
    OPS_ENABLE      = 0x01, /*!< enable */
    OPS_RESET       = 0x00, /*!< reset */
    OPS_SET         = 0x01, /*!< set */
    OPS_CLOSE       = 0x00, /*!< Close */
    OPS_OPEN        = 0x01, /*!< Open */
    VAL_EXCLUDE     = 0x00, /*!< value is not included */
    VAL_INCLUDE     = 0x01, /*!< value is included */
    INFO_ABSENCE    = 0x00, /*!< infomation is not present */
    INFO_PRESENT    = 0x01, /*!< infomation is present */
} uci_ops_sw_e;

#ifdef __cplusplus
}
#endif

#endif // _UCI_TYPES_COMMON_H_

/** @} */
