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
 * @defgroup uh_cfg Configuration
 * @brief   Configure the memory consumption and communication protection of UCI Host Library
 * @{
 * @ingroup uci_host
 * @{
 * @file    uh_cfg.h
 * @brief   Configure the UCI Host Library statically
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 */

#ifndef _UCI_HOST_CFG_H_
#define _UCI_HOST_CFG_H_

#ifndef UH_UWBS_RESET_TIMEOUT
    #define UH_UWBS_RESET_TIMEOUT   500 /*!< The time duration from UWBS reset to the the first NTF */
#endif

#ifndef UH_RESP_GUARD_TIMEOUT
    #define UH_RESP_GUARD_TIMEOUT   100  /*!< Guard timer for waiting response from UWBS in ms */
#endif

#ifndef UH_REASM_GUARD_TIMEOUT
    #define UH_REASM_GUARD_TIMEOUT  50  /*!< Guard timer for reassembling segmentations in ms */
#endif

#ifndef UH_PLAT_PKT_SLOTS
    #define UH_PLAT_PKT_SLOTS       4   /*!< give more records if you get notice like \ref UEC_INTL_SLOTS_OVERFLOW */
#endif

#ifndef UH_RETRV_BACK_SESS_CFG
    #define UH_RETRV_BACK_SESS_CFG  1   /*!< Set 1 to retrieve back the configurations of sessions while they are being configured */
#endif

#ifndef UH_PARSE_LONG_MESSAGE
    #define UH_PARSE_LONG_MESSAGE   0   /*!< The UCI Host assumes that @ref UH_MAX_PARSE_DUMP_BUF is deep enough for parsing all Responses and Notifications \n
                                            Set to 1 if you need to parse for those UCI Messages have lots of TLVs */
#endif

#ifndef UH_MAX_PARSE_DUMP_BUF
    #if (UH_PARSE_LONG_MESSAGE == 1)
        #define UH_MAX_PARSE_DUMP_BUF   1024    /*!< Keep it larger than the size of the maximum messages you may receive */
    #else
        #define UH_MAX_PARSE_DUMP_BUF   256     /*!< For those messages from UWBS with no segmentations, 256 is good enough */
    #endif
#endif

#endif // _UCI_HOST_CFG_H_

/** @} */
/** @} */
