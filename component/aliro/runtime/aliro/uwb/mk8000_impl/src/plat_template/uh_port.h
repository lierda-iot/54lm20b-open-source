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
 * @defgroup uh_port Porting
 * @brief   The facilities needed to impl by your Platform
 * @{
 * @ingroup uci_host
 * @{
 * @file    uh_port.h
 * @brief   APIs to send data over platform and other helper fuctions
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 */

#ifndef _UCI_HOST_PORT_H_
#define _UCI_HOST_PORT_H_

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   UCI Host requests to get scheduled
 * @note    The timing of calling this API  \n
 *          - when user called UCI APIs in @ref easy_intf.h or @ref raw_intf.h \n
 *          - there are UCI Message frames pending to be send \n
 *          - data from hardware driver pending to be processed
 * @note    User should call @ref uh_easy_loop as soon as possible
 */
void uh_sched_me(void);

/**
 * @brief   Initialize the bus that used to send and receive UCI Message frames
 * @param[in]   bus_id bus id
 * @note    UCI Host only calls this API when creating a bus instance
 */
void uh_intf_open(uint32_t bus_id);

/**
 * @brief   Close the bus that no longer needed
 * @param[in]   bus_id bus id
 * @note    UCI Host only calls this API when all UWBS instances that used to belong to this @p bus_id bus were destroyed
*/
void uh_intf_close(uint32_t bus_id);

/**
 * @brief   Send UCI Message segmentation to specific UWBS instance over specific bus
 * @param[in]   bus_id bus id
 * @param[in]   uwbs_id uwbs id
 * @param[in]   buf data pending to send
 * @param[in]   len number of bytes to send
 * @note    The UCI host will keep the content pointed to by @p buf valid until a response is obtained from UWBS or a timeout occurs
 * @return  send result
 *  @retval 0 success
 *  @retval !0 failure
 */
int32_t uh_send(uint32_t bus_id, uint32_t uwbs_id, uint8_t const *buf, uint16_t len);

/**
 * @brief   Release the buffer that has been processed
 * @param[in]   bus_id bus id
 * @param[in]   uwbs_id uwbs id
 * @param[in]   ptr buffer pending to be released
 * @note    Before this function gets called, the buffer content provided to @ref uh_plat_submit_pkt cannot be changed
 */
void uh_buf_release(uint32_t bus_id, uint32_t uwbs_id, uint8_t const *ptr);

/**
 * @brief   Malloc memory
 * @param[in]   len number of bytes to be malloc
 * @note    The return address must be 32-bits aligned
 * @return  malloc result
 *  @retval NULL failure
 *  @retval !NULL success
 */
void *uh_malloc(uint16_t len);

/**
 * @brief   Free memory
 * @param[in]   ptr memory pending to be free
 */
void uh_free(void* ptr);

/**
 * @brief   Enter critical section
 * @return  value that related to specified platform
 */
uint32_t uh_enter_critical(void);

/**
 * @brief   Exit from critical section
 * @param[in]   key value returned from @ref uh_enter_critical
 */
void uh_exit_critical(uint32_t key);

/**
 * @brief   Recover or restore platform internal flags/variables when timeout event occurs
 * @param[in]   bus_id bus id
 * @param[in]   uwbs_id uwbs id
 * @note    This API gets called when the UCI Host can't get response in time from a specific UWBS instance   \n
 *          It means that giving the platform a chance to do things like clean-up when time-out happens
*/
void uh_recov_from_timeout(uint32_t bus_id, uint32_t uwbs_id);

/**
 * @brief   Get the current time in ms
 * @return  current time
 */
uint32_t uh_get_tick(void);

/**
 * @brief   Process data submitted by the platform layer
 * @param[in]   bid bus id
 * @param[in]   uid uwbs id
 * @param[in]   buf data to be processed
 * @param[in]   len Number of bytes of data to be processed
 * @note    User should call this API while hardware bus received data from UBWS \n
 *          The content pointed to by @p buf should remain unchanged until @ref uh_buf_release gets called since UCI Host will NOT malloc to save data from platform \n
 *          Parameters @p bid and @p uid must be the same as when the UWBS instance was created through @ref uh_create_uwbs
 * @return  Submit result, refer to @ref uh_err_codes_e
 */
extern int32_t uh_plat_submit_pkt(uint32_t bid, uint32_t uid, uint8_t const *buf, uint16_t len);

/**
 * @brief   Send complete event trigger by platform
 * @param[in]   bid bus id
 * @param[in]   uid uwbs id
 * @note    The platform should call this API every time the previous UCI Message(segmentation) had been sent
*/
extern void uh_plat_send_cmplt(uint32_t bid, uint32_t uid);

#ifdef __cplusplus
}
#endif

#endif // _UCI_HOST_PORT_H_

/** @} */
/** @} */
