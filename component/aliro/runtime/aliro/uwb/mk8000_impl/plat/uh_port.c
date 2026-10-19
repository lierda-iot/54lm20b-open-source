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

#include "sdk_common.h"
#include "boards.h"
#include "nrf_log.h"
#include "app_util_platform.h"
#include "app_timer.h"
#include "mem_manager.h"

#include "uh_defs.h"
#include "uh_debug.h"
#include "uh_intf_cfg.h"
#include "uh_port.h"

void uh_buf_release(uint32_t bus_id, uint32_t uwbs_id, uint8_t const *ptr)
{
    // do as defined by your platform and implementation
    UH_TRACE3("uwbs:[%u:%u] ptr:[%p]", bus_id, uwbs_id, (void *)ptr);
}

void *uh_malloc(uint16_t len)
{
    return nrf_malloc(len);
}

void uh_free(void* ptr)
{
    nrf_free(ptr);
}

uint32_t uh_enter_critical(void)
{
    uint8_t nested;

    app_util_critical_region_enter(&nested);

    return nested;
}

void uh_exit_critical(uint32_t key)
{
    app_util_critical_region_exit((uint8_t)key);
}

uint32_t uh_get_tick(void)
{
    uint32_t ticks = app_timer_cnt_get();

    uint32_t ms = (1000 * ticks * (APP_TIMER_CONFIG_RTC_FREQUENCY + 1)) / APP_TIMER_CLOCK_FREQ;

    return ms;
}

#if (UH_INTF_SPI_FDX == 1)
    #include "_uh_port_spi_fdx.c"
#elif (UH_INTF_UART == 1)
    #include "_uh_port_uart.c"
#elif (UH_INTF_UART_HSK == 1)
    #include "_uh_port_uart_hsk.c"
#endif
