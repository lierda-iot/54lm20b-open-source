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
 * @file    uh_intf_cfg.h
 * @brief   Select the bus to inetract with UWBS
 * @author  Mauna Kea Semiconductor
 * @copyright   Copyright (c) 2019-2026 Mauna Kea Semiconductor
 *              All rights reserved.
 * @date    2026-5-26
 * @ingroup uh_port
 * @{
 */

#ifndef _UCI_HOST_INTF_CFG_H_
#define _UCI_HOST_INTF_CFG_H_

#define UH_INTF_SPI_FDX    0       // over full-duplex spi
#define UH_INTF_UART       1       // over uart without handshake
#define UH_INTF_UART_HSK   0       // over uart with handshake

#if (UH_INTF_SPI_FDX + UH_INTF_UART + UH_INTF_UART_HSK) > 1
    #error do not enable more than one type of interfaces simultaneously
#elif (UH_INTF_SPI_FDX + UH_INTF_UART + UH_INTF_UART_HSK) == 0
    #error enable at least one type of interface
#endif

#if (UH_INTF_UART + UH_INTF_UART_HSK) == 1
    #define UH_INTF_UART_BAUDRATE  921600
#endif

#define UH_RECV_BUF_ITEMS       4       // give more buffers if your platform misses UCI Messages from UWBS
#define UH_RECV_BUF_LEN         1664    // the maximum bytes of one UCI Message is 259
                                        // but we slightly modify the definition of field RFU of UCI Headr to transmit Radar raw data or Debug CSI in one packet
                                        // and increase this marco to 1664

#endif // _UCI_HOST_INTF_CFG_H_

/** @} */
