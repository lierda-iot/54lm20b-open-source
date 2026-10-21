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

#ifndef _UCI_HOST_DEBUG_H_
#define _UCI_HOST_DEBUG_H_

#include <zephyr/logging/log.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UH_DEBUG

#ifdef UH_DEBUG

#define UH_TRACE(msg, ...)      printk(msg, ##__VA_ARGS__)
#define UH_TRACE0(msg, ...)     printk("%s " msg "\r\n", __func__, ##__VA_ARGS__)
#else
#define UH_TRACE(msg, ...)
#define UH_TRACE0(msg, ...)
#endif

#define UH_TRACE1(msg, ...)     UH_TRACE0(msg, ##__VA_ARGS__)
#define UH_TRACE2(msg, ...)     UH_TRACE0(msg, ##__VA_ARGS__)
#define UH_TRACE3(msg, ...)     UH_TRACE0(msg, ##__VA_ARGS__)
#define UH_TRACE4(msg, ...)     UH_TRACE0(msg, ##__VA_ARGS__)
#define UH_TRACE5(msg, ...)     UH_TRACE0(msg, ##__VA_ARGS__)

// uncomment marco UH_ASSERT_ON at the beginning to let UCI Host do some arguments checking and catch on failure
// comment it to save execution time and code size if you will never passing invalid parameters to UCI Host APIs
#define UH_ASSERT_ON

#ifdef UH_ASSERT_ON

#include <zephyr/sys/__assert.h>

#define UH_ASSERT(exp, msg, ...)    do {                                                \
                                        if (!(exp)) {                                   \
                                            printk("%s " msg "\r\n", __func__, ##__VA_ARGS__); \
                                            __ASSERT(exp, msg);                         \
                                        }                                               \
                                    } while (0)
#else
#define UH_ASSERT(exp, msg, ...)
#endif

#define printf printk

#ifdef __cplusplus
}
#endif

#endif // _UCI_HOST_DEBUG_H_

/** @} */
