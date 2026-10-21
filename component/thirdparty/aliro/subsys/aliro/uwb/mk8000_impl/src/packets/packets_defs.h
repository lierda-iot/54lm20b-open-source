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
 * @defgroup uci_packets Packets
 * @brief   The definitions about to pack and deapck UCI Messages
 * @{
 * @ingroup uci_host
 * @{
 * @file    packets_defs.h
 * @brief   Define UCI Message format and OPs tables
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 */

#ifndef _UCI_PACKETS_DEFS_H_
#define _UCI_PACKETS_DEFS_H_

#include "mk_list.h"
#include "uh_debug.h"
#include "uh_utils.h"
#include "uh_port.h"
#include "../types/uci_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MT_DATA             0   /*!< Data packet */
#define MT_CMD              1   /*!< Control packet - Command */
#define MT_RSP              2   /*!< Control packet - Response */
#define MT_NTF              3   /*!< Control packet - Notification */

#define PKT_HDR_LEN         4                           /*!< bytes of UCI packet HDR */
#define PKT_MT(oct0)        (((oct0) >> 5) & 0x07)      /*!< fetch Message Type from the first byte of UCI Header */

#define PKT_SET_PLD_LEN(len, hdr)   do { ((hdr)[2] = (len) >> 8); ((hdr)[3] = (len) & 0xFF); } while (0)
                                                            /*!< update Length field  */
#define PKT_PLD_LEN(oct2, oct3)     ((uint16_t)(((oct2) << 8) | (oct3)))
                                                            /*!< calculate the length of Payload from the fourth bytes from UCI Header */

// Format of Control packets
/*
|   3   | 1 |    4    |  2  |      6      |        8        |        8        |      L Bytes   |
|   MT  |PBF|   GID   | RFU |     OID     |       RFU       |      Length     |      Payload   |
*/
#define GID_CORE            0   /*!< UCI Core Group */
#define GID_SESSION_CFG     1   /*!< UCI Session Config Group */
#define GID_SESSION_CTRL    2   /*!< UCI Ranging Session Control Group */
#define GID_VENDOR          14  /*!< UCI Vendor Group */

#define CTRL_PKT_KEY(mt, gid, oid)  ((uint16_t)(((mt & 0x07) << 13) | ((gid & 0x0F) << 8) | (oid & 0x3F)))
                                                            /*!< generate key from MT, GID and OID */
#define CTRL_PKT_PBF(oct0)          (((oct0) >> 4) & 0x01)  /*!< fetch Packet Boundary Flag from the first byte of UCI Header */
#define CTRL_PKT_GID(oct0)          ((oct0) & 0x0F)         /*!< fetch Group Id from the first byte of UCI Header */
#define CTRL_PKT_OID(oct1)          ((oct1) & 0x3F)         /*!< fetch Opcode Id from the second byte of UCI Header */

#define CTRL_PKT_RESP_2_KEY(oct0, oct1) ((uint16_t)((((oct0) & 0xEF) << 8) | (oct1)))
                                                            /*!< get GID and OID combination but discard the PBF part */

#define CTRL_PKT_CMD_2_KEY(oct0, oct1)  ((uint16_t)((((oct0 | 0x40) & 0x4F) << 8) | (oct1)))
                                                            /*!< get corresponding Response from GID and OID combination */

#define MAX_CTRL_PKT_PLD_SIZE       255                     /*!< maximum payload size of UCI Control Packet is 255 octets */
#define CTRL_PKT_MAX_SIZE           (PKT_HDR_LEN + MAX_CTRL_PKT_PLD_SIZE)
                                                            /*!< maximum size of one complete UCI Message or UCI Message segmentation */

// Format of Data packets
/*
|   3   | 1 |    4    |        8        |        16       |      L Bytes   |
|   MT  |PBF|   DPF   |       RFU       |      Length     |      Payload   |
*/
#define DATA_MESSAGE_SND        1   /*!< Host sends Application Data to UWBS using Bypass LL Mode */
#define DATA_MESSAGE_RCV        2   /*!< Host receives Application Data from UWBS using Bypass LL Mode */
#define LL_DATA_MESSAGE_SND     3   /*!< Host sends Application Data to UWBS using Logical Link Mode */
#define LL_DATA_MESSAGE_RCV     4   /*!< Host receives Application Data from UWBS using Logical Link Mode */
#define DATA_PKT_DPF(oct0)      ((oct0) & 0x0F)     /*!< fetch Data Packet Format from the first byte of UCI Header */

/**
 * @brief   Opcode Identifier(Core)
 */
typedef enum {
    OID_CORE_DEVICE_RESET           = 0,    /*!< Request for UWBS reset */
    OID_CORE_DEVICE_STATE_NTF       = 1,    /*!< UWBS notifies current state of the UWBS */
    OID_CORE_GET_DEVICE_INFO        = 2,    /*!< To get the UWBS device information */
    OID_CORE_GET_CAPS_INFO          = 3,    /*!< To get the UWBS capability information */
    OID_CORE_SET_CONFIG             = 4,    /*!< To set the UWBS device configurations */
    OID_CORE_GET_CONFIG             = 5,    /*!< To get the UWB device configurations */
    OID_CORE_GENERIC_ERROR_NTF      = 7,    /*!< Notifies any generic errors in UWBS */
    OID_CORE_QUERY_UWBS_TIMESTAMP   = 8,    /*!< To query the UWBS Timestamp */
    OID_CORE_MAX,
} uci_core_oid_e;

/**
 * @brief   UCI command table(Core)
 */
typedef enum {
    UCI_CORE_DEVICE_RESET_CMD = CTRL_PKT_KEY(MT_CMD, GID_CORE, OID_CORE_DEVICE_RESET),
    UCI_CORE_DEVICE_RESET_RSP = CTRL_PKT_KEY(MT_RSP, GID_CORE, OID_CORE_DEVICE_RESET),
    UCI_CORE_DEVICE_STATE_NTF = CTRL_PKT_KEY(MT_NTF, GID_CORE, OID_CORE_DEVICE_STATE_NTF),

    UCI_CORE_GET_DEVICE_INFO_CMD = CTRL_PKT_KEY(MT_CMD, GID_CORE, OID_CORE_GET_DEVICE_INFO),
    UCI_CORE_GET_DEVICE_INFO_RSP = CTRL_PKT_KEY(MT_RSP, GID_CORE, OID_CORE_GET_DEVICE_INFO),

    UCI_CORE_GET_CAPS_INFO_CMD = CTRL_PKT_KEY(MT_CMD, GID_CORE, OID_CORE_GET_CAPS_INFO),
    UCI_CORE_GET_CAPS_INFO_RSP = CTRL_PKT_KEY(MT_RSP, GID_CORE, OID_CORE_GET_CAPS_INFO),

    UCI_CORE_SET_CONFIG_CMD = CTRL_PKT_KEY(MT_CMD, GID_CORE, OID_CORE_SET_CONFIG),
    UCI_CORE_SET_CONFIG_RSP = CTRL_PKT_KEY(MT_RSP, GID_CORE, OID_CORE_SET_CONFIG),

    UCI_CORE_GET_CONFIG_CMD = CTRL_PKT_KEY(MT_CMD, GID_CORE, OID_CORE_GET_CONFIG),
    UCI_CORE_GET_CONFIG_RSP = CTRL_PKT_KEY(MT_RSP, GID_CORE, OID_CORE_GET_CONFIG),

    UCI_CORE_GENERIC_ERROR_NTF = CTRL_PKT_KEY(MT_NTF, GID_CORE, OID_CORE_GENERIC_ERROR_NTF),

    UCI_CORE_QUERY_UWBS_TIMESTAMP_CMD = CTRL_PKT_KEY(MT_CMD, GID_CORE, OID_CORE_QUERY_UWBS_TIMESTAMP),
    UCI_CORE_QUERY_UWBS_TIMESTAMP_RSP = CTRL_PKT_KEY(MT_RSP, GID_CORE, OID_CORE_QUERY_UWBS_TIMESTAMP),
} uci_core_cmd_e;

/**
 * @brief   Opcode Identifier(Session Config)
 */
typedef enum {
    OID_SESSION_INIT                    = 0,    /*!< UWB session creation request for requested session type */
    OID_SESSION_DEINIT                  = 1,    /*!< Request for destroying the requested UWB session */
    OID_SESSION_STATUS_NTF              = 2,    /*!< Notifies the current UWB session state */
    OID_SESSION_SET_APP_CONFIG          = 3,    /*!< Configuration request for UWB session with specified configurations */
    OID_SESSION_GET_APP_CONFIG          = 4,    /*!< To get the current configuration for specified UWB session */
    OID_SESSION_GET_COUNT               = 5,    /*!< To get the number of UWB session created in UWBS device */
    OID_SESSION_GET_STATE               = 6,    /*!< To get the current state of the UWB session */
    OID_SESSION_UPDATE_CONTROLLER_MULTICAST_LIST
                                        = 7,    /*!< To update the multicast list */
    OID_SESSION_UPDATE_DT_ANCHOR_RANGING_ROUNDS
                                        = 8,    /*!< To configure the active ranging rounds and ranging role of DT-Anchors */
    OID_SESSION_UPDATE_DT_TAG_RANGING_ROUNDS
                                        = 9,    /*!< To configure the active ranging rounds of DT-Tags */
    OID_SESSION_QUERY_DATA_SIZE_IN_RANGING
                                        = 11,   /*!< To query the max Application Data size which can be sent by the UWBS in one Ranging Round */
    OID_SESSION_SET_HUS_CONTROLLER_CONFIG
                                        = 12,   /*!< To configure the Phase list for the Controller HUS Session */
    OID_SESSION_SET_HUS_CONTROLEE_CONFIG
                                        = 13,   /*!< To configure the Phase list for the Controllee HUS Session */
    OID_SESSION_DTPCM_CONFIG            = 14,   /*!< To configure the DTPCM configuration */
    OID_SESS_CFG_MAX,
} uci_sess_cfg_oid_e;

/**
 * @brief   UCI command table(Session Config)
 */
typedef enum {
    UCI_SESSION_INIT_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CFG, OID_SESSION_INIT),
    UCI_SESSION_INIT_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CFG, OID_SESSION_INIT),

    UCI_SESSION_DEINIT_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CFG, OID_SESSION_DEINIT),
    UCI_SESSION_DEINIT_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CFG, OID_SESSION_DEINIT),
    UCI_SESSION_STATUS_NTF = CTRL_PKT_KEY(MT_NTF, GID_SESSION_CFG, OID_SESSION_STATUS_NTF),

    UCI_SESSION_SET_APP_CONFIG_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CFG, OID_SESSION_SET_APP_CONFIG),
    UCI_SESSION_SET_APP_CONFIG_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CFG, OID_SESSION_SET_APP_CONFIG),

    UCI_SESSION_GET_APP_CONFIG_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CFG, OID_SESSION_GET_APP_CONFIG),
    UCI_SESSION_GET_APP_CONFIG_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CFG, OID_SESSION_GET_APP_CONFIG),

    UCI_SESSION_GET_COUNT_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CFG, OID_SESSION_GET_COUNT),
    UCI_SESSION_GET_COUNT_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CFG, OID_SESSION_GET_COUNT),

    UCI_SESSION_GET_STATE_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CFG, OID_SESSION_GET_STATE),
    UCI_SESSION_GET_STATE_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CFG, OID_SESSION_GET_STATE),

    UCI_SESSION_UPDATE_CONTROLLER_MULTICAST_LIST_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CFG, OID_SESSION_UPDATE_CONTROLLER_MULTICAST_LIST),
    UCI_SESSION_UPDATE_CONTROLLER_MULTICAST_LIST_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CFG, OID_SESSION_UPDATE_CONTROLLER_MULTICAST_LIST),
    UCI_SESSION_UPDATE_CONTROLLER_MULTICAST_LIST_NTF = CTRL_PKT_KEY(MT_NTF, GID_SESSION_CFG, OID_SESSION_UPDATE_CONTROLLER_MULTICAST_LIST),

    UCI_SESSION_UPDATE_DT_ANCHOR_RANGING_ROUNDS_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CFG, OID_SESSION_UPDATE_DT_ANCHOR_RANGING_ROUNDS),
    UCI_SESSION_UPDATE_DT_ANCHOR_RANGING_ROUNDS_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CFG, OID_SESSION_UPDATE_DT_ANCHOR_RANGING_ROUNDS),

    UCI_SESSION_UPDATE_DT_TAG_RANGING_ROUNDS_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CFG, OID_SESSION_UPDATE_DT_TAG_RANGING_ROUNDS),
    UCI_SESSION_UPDATE_DT_TAG_RANGING_ROUNDS_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CFG, OID_SESSION_UPDATE_DT_TAG_RANGING_ROUNDS),

    UCI_SESSION_QUERY_DATA_SIZE_IN_RANGING_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CFG, OID_SESSION_QUERY_DATA_SIZE_IN_RANGING),
    UCI_SESSION_QUERY_DATA_SIZE_IN_RANGING_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CFG, OID_SESSION_QUERY_DATA_SIZE_IN_RANGING),

    UCI_SESSION_SET_HUS_CONTROLLER_CONFIG_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CFG, OID_SESSION_SET_HUS_CONTROLLER_CONFIG),
    UCI_SESSION_SET_HUS_CONTROLLER_CONFIG_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CFG, OID_SESSION_SET_HUS_CONTROLLER_CONFIG),

    UCI_SESSION_SET_HUS_CONTROLEE_CONFIG_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CFG, OID_SESSION_SET_HUS_CONTROLEE_CONFIG),
    UCI_SESSION_SET_HUS_CONTROLEE_CONFIG_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CFG, OID_SESSION_SET_HUS_CONTROLEE_CONFIG),

    UCI_SESSION_DTPCM_CONFIG_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CFG, OID_SESSION_DTPCM_CONFIG),
    UCI_SESSION_DTPCM_CONFIG_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CFG, OID_SESSION_DTPCM_CONFIG),
    UCI_SESSION_DTPCM_CONFIG_NTF = CTRL_PKT_KEY(MT_NTF, GID_SESSION_CFG, OID_SESSION_DTPCM_CONFIG),
} uci_sess_cfg_cmd_e;

/**
 * @brief   Opcode Identifier(Session Control)
 */
typedef enum {
    OID_SESSION_START                   = 0,    /*!< To activate the UWB ranging session */
    OID_SESSION_INFO                    = 0,    /*!< Notifies the ranging results from UWBS device after ranging session has activated */
    OID_SESSION_STOP                    = 1,    /*!< To deactivate the ranging session */
    OID_SESSION_GET_RANGING_COUNT       = 3,    /*!< To get the number ranging round attempted */
    OID_SESSION_DATA_CREDIT_NTF         = 4,    /*!< Notification to indicate that data packet is successfully received by UWBS */
    OID_SESSION_DATA_XFER_STATUS_NTF    = 5,    /*!< Notification to indicate the status of in-band data transfer */
    OID_SESSION_ROLE_CHANGE_NTF         = 6,    /*!< Notification to indicate role change of a Controlee */
    OID_LOGICAL_LINK_CREATE             = 7,    /*!< To create a logical link for data exchange */
    OID_LOGICAL_LINK_CLOSE              = 8,    /*!< To close a logical link for data exchange */
    OID_LOGICAL_LINK_UWBS_CLOSE_NTF     = 9,    /*!< UWBS NTF to close a logical link for data exchange */
    OID_LOGICAL_LINK_UWBS_CREATE_NTF    = 10,   /*!< UWBS NTF to create a logical link for data exchange */
    OID_LOGICAL_LINK_GET_PARAM          = 11,   /*!< To get logical link layer parameters configurations */
    OID_SESS_CTRL_MAX,
} uci_sess_ctrl_oid_e;

/**
 * @brief   UCI command table(Session Control)
 */
typedef enum {
    UCI_SESSION_START_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CTRL, OID_SESSION_START),
    UCI_SESSION_START_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CTRL, OID_SESSION_START),

    UCI_SESSION_INFO_NTF = CTRL_PKT_KEY(MT_NTF, GID_SESSION_CTRL, OID_SESSION_INFO),

    UCI_SESSION_STOP_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CTRL, OID_SESSION_STOP),
    UCI_SESSION_STOP_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CTRL, OID_SESSION_STOP),

    UCI_SESSION_GET_RANGING_COUNT_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CTRL, OID_SESSION_GET_RANGING_COUNT),
    UCI_SESSION_GET_RANGING_COUNT_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CTRL, OID_SESSION_GET_RANGING_COUNT),

    UCI_SESSION_DATA_CREDIT_NTF = CTRL_PKT_KEY(MT_NTF, GID_SESSION_CTRL, OID_SESSION_DATA_CREDIT_NTF),
    UCI_SESSION_DATA_XFER_STATUS_NTF = CTRL_PKT_KEY(MT_NTF, GID_SESSION_CTRL, OID_SESSION_DATA_XFER_STATUS_NTF),
    UCI_SESSION_ROLE_CHANGE_NTF = CTRL_PKT_KEY(MT_NTF, GID_SESSION_CTRL, OID_SESSION_ROLE_CHANGE_NTF),

    UCI_LOGICAL_LINK_CREATE_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CTRL, OID_LOGICAL_LINK_CREATE),
    UCI_LOGICAL_LINK_CREATE_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CTRL, OID_LOGICAL_LINK_CREATE),
    UCI_LOGICAL_LINK_CREATE_NTF = CTRL_PKT_KEY(MT_NTF, GID_SESSION_CTRL, OID_LOGICAL_LINK_CREATE),

    UCI_LOGICAL_LINK_CLOSE_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CTRL, OID_LOGICAL_LINK_CLOSE),
    UCI_LOGICAL_LINK_CLOSE_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CTRL, OID_LOGICAL_LINK_CLOSE),

    UCI_LOGICAL_LINK_UWBS_CLOSE_NTF = CTRL_PKT_KEY(MT_NTF, GID_SESSION_CTRL, OID_LOGICAL_LINK_UWBS_CLOSE_NTF),
    UCI_LOGICAL_LINK_UWBS_CREATE_NTF = CTRL_PKT_KEY(MT_NTF, GID_SESSION_CTRL, OID_LOGICAL_LINK_UWBS_CREATE_NTF),

    UCI_LOGICAL_LINK_GET_PARAM_CMD = CTRL_PKT_KEY(MT_CMD, GID_SESSION_CTRL, OID_LOGICAL_LINK_GET_PARAM),
    UCI_LOGICAL_LINK_GET_PARAM_RSP = CTRL_PKT_KEY(MT_RSP, GID_SESSION_CTRL, OID_LOGICAL_LINK_GET_PARAM),
} uci_sess_ctrl_cmd_e;

/**
 * @brief   Opcode Identifier(Vendor)
 */
typedef enum {
    OID_VENDOR_USER_DEFINED_DATA        = 5,
    OID_VENDOR_DEBUG_GET_BL_VER         = 8,
    OID_VENDOR_DEBUG_GET_APP_VER        = 9,
    OID_VENDOR_DEBUG_FLASH_OPEN         = 15,
    OID_VENDOR_REBOOT                   = 23,
    OID_VENDOR_RADAR_RAW_DATA           = 26,
    OID_VENDOR_SHELF_MODE               = 27,
    OID_VENDOR_DEBUG_WRITE_NVM          = 32,
    OID_VENDOR_DEBUG_READ_NVM           = 33,
    OID_VENDOR_DEBUG_CSI                = 35,
    OID_VENDOR_DATA_XFER_SECURITY_SET   = 36,
    OID_VENDOR_DATA_XFER_START          = 37,
    OID_VENDOR_DATA_XFER_STOP           = 38,
    OID_VENDOR_DATA_XFER_WRITE          = 39,
    OID_VENDOR_DATA_XFER_NTF            = 40,
    OID_VENDOR_SET_RF_SWITCHER          = 42,
    OID_VEND_MAX,
} uci_vend_oid_e;

/**
 * @brief   UCI command table(Vendor)
 */
typedef enum {
    UCI_VENDOR_USER_DEFINED_DATA_CMD = CTRL_PKT_KEY(MT_CMD, GID_VENDOR, OID_VENDOR_USER_DEFINED_DATA),
    UCI_VENDOR_USER_DEFINED_DATA_RSP = CTRL_PKT_KEY(MT_RSP, GID_VENDOR, OID_VENDOR_USER_DEFINED_DATA),
    UCI_VENDOR_USER_DEFINED_DATA_NTF = CTRL_PKT_KEY(MT_NTF, GID_VENDOR, OID_VENDOR_USER_DEFINED_DATA),

    UCI_VENDOR_GET_BL_VER_CMD = CTRL_PKT_KEY(MT_CMD, GID_VENDOR, OID_VENDOR_DEBUG_GET_BL_VER),
    UCI_VENDOR_GET_BL_VER_RSP = CTRL_PKT_KEY(MT_RSP, GID_VENDOR, OID_VENDOR_DEBUG_GET_BL_VER),

    UCI_VENDOR_GET_APP_VER_CMD = CTRL_PKT_KEY(MT_CMD, GID_VENDOR, OID_VENDOR_DEBUG_GET_APP_VER),
    UCI_VENDOR_GET_APP_VER_RSP = CTRL_PKT_KEY(MT_RSP, GID_VENDOR, OID_VENDOR_DEBUG_GET_APP_VER),

    UCI_VENDOR_DEBUG_FLASH_OPEN_CMD = CTRL_PKT_KEY(MT_CMD, GID_VENDOR, OID_VENDOR_DEBUG_FLASH_OPEN),
    UCI_VENDOR_DEBUG_FLASH_OPEN_RSP = CTRL_PKT_KEY(MT_RSP, GID_VENDOR, OID_VENDOR_DEBUG_FLASH_OPEN),

    UCI_VENDOR_REBOOT_CMD = CTRL_PKT_KEY(MT_CMD, GID_VENDOR, OID_VENDOR_REBOOT),
    UCI_VENDOR_REBOOT_RSP = CTRL_PKT_KEY(MT_RSP, GID_VENDOR, OID_VENDOR_REBOOT),

    UCI_VENDOR_SHELF_MODE_CMD = CTRL_PKT_KEY(MT_CMD, GID_VENDOR, OID_VENDOR_SHELF_MODE),
    UCI_VENDOR_SHELF_MODE_RSP = CTRL_PKT_KEY(MT_RSP, GID_VENDOR, OID_VENDOR_SHELF_MODE),

    UCI_VENDOR_DEBUG_WRITE_NVM_CMD = CTRL_PKT_KEY(MT_CMD, GID_VENDOR, OID_VENDOR_DEBUG_WRITE_NVM),
    UCI_VENDOR_DEBUG_WRITE_NVM_RSP = CTRL_PKT_KEY(MT_RSP, GID_VENDOR, OID_VENDOR_DEBUG_WRITE_NVM),

    UCI_VENDOR_DEBUG_READ_NVM_CMD = CTRL_PKT_KEY(MT_CMD, GID_VENDOR, OID_VENDOR_DEBUG_READ_NVM),
    UCI_VENDOR_DEBUG_READ_NVM_RSP = CTRL_PKT_KEY(MT_RSP, GID_VENDOR, OID_VENDOR_DEBUG_READ_NVM),

    UCI_VENDOR_RADAR_RAW_DATA_NTF = CTRL_PKT_KEY(MT_NTF, GID_VENDOR, OID_VENDOR_RADAR_RAW_DATA),
    UCI_VENDOR_DEBUG_CSI_NTF = CTRL_PKT_KEY(MT_NTF, GID_VENDOR, OID_VENDOR_DEBUG_CSI),

    UCI_VENDOR_DATA_XFER_SECURITY_SET_CMD = CTRL_PKT_KEY(MT_CMD, GID_VENDOR, OID_VENDOR_DATA_XFER_SECURITY_SET),
    UCI_VENDOR_DATA_XFER_SECURITY_SET_RSP = CTRL_PKT_KEY(MT_RSP, GID_VENDOR, OID_VENDOR_DATA_XFER_SECURITY_SET),

    UCI_VENDOR_DATA_XFER_START_CMD = CTRL_PKT_KEY(MT_CMD, GID_VENDOR, OID_VENDOR_DATA_XFER_START),
    UCI_VENDOR_DATA_XFER_START_RSP = CTRL_PKT_KEY(MT_RSP, GID_VENDOR, OID_VENDOR_DATA_XFER_START),

    UCI_VENDOR_DATA_XFER_STOP_CMD  = CTRL_PKT_KEY(MT_CMD, GID_VENDOR, OID_VENDOR_DATA_XFER_STOP),
    UCI_VENDOR_DATA_XFER_STOP_RSP  = CTRL_PKT_KEY(MT_RSP, GID_VENDOR, OID_VENDOR_DATA_XFER_STOP),

    UCI_VENDOR_DATA_XFER_WRITE_CMD = CTRL_PKT_KEY(MT_CMD, GID_VENDOR, OID_VENDOR_DATA_XFER_WRITE),
    UCI_VENDOR_DATA_XFER_WRITE_RSP = CTRL_PKT_KEY(MT_RSP, GID_VENDOR, OID_VENDOR_DATA_XFER_WRITE),
    UCI_VENDOR_DATA_XFER_NTF     = CTRL_PKT_KEY(MT_NTF, GID_VENDOR, OID_VENDOR_DATA_XFER_NTF),

    UCI_VENDOR_SET_RF_SWITCHER_CMD = CTRL_PKT_KEY(MT_CMD, GID_VENDOR, OID_VENDOR_SET_RF_SWITCHER),
    UCI_VENDOR_SET_RF_SWITCHER_RSP = CTRL_PKT_KEY(MT_RSP, GID_VENDOR, OID_VENDOR_SET_RF_SWITCHER),

} uci_vend_cmd_e;

#ifdef __cplusplus
}
#endif

#endif // _UCI_PACKETS_DEFS_H_

/** @} */
/** @} */
