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
 * @defgroup uh_plat Platform
 * @brief   Accept data and events trigger by the platform
 * @{
 * @ingroup uci_host
 * @{
 * @file    uh_plat.h
 * @brief   Accept data and events trigger by the platform
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 */

#ifndef _UCI_HOST_PLATFORM_H_
#define _UCI_HOST_PLATFORM_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Process data submitted by the platform layer
 * @param[in]   bid bus id
 * @param[in]   uid uwbs id
 * @param[in]   buf data to be processed
 * @param[in]   len Number of bytes of data to be processed
 * @note    The platform should call this API while hardware bus received data from UBWS \n
 *          The content pointed to by @p buf should remain unchanged until @ref uh_buf_release gets called since UCI Host will NOT malloc to save data from platform \n
 *          Parameters @p bid and @p uid must be the same as when the UWBS instance was created through @ref uh_create_uwbs
 * @return  Submit result, refer to @ref uh_err_codes_e
 */
int32_t uh_plat_submit_pkt(uint32_t bid, uint32_t uid, uint8_t const *buf, uint16_t len);

/**
 * @brief   Send complete event trigger by platform
 * @param[in]   bid bus id
 * @param[in]   uid uwbs id
 * @note    The platform should call this API every time the previous UCI Message(segmentation) had been sent
*/
void uh_plat_send_cmplt(uint32_t bid, uint32_t uid);

#ifdef __cplusplus
}
#endif

#endif // _UCI_HOST_PLATFORM_H_

/** @} */
/** @} */
