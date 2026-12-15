#ifndef BADGE_CLOCK_H
#define BADGE_CLOCK_H

/* BADGE 主控没有外部 32.768 kHz 晶体，GRTC 依赖板上可用时钟。 */
#if !defined(CONFIG_BADGE_REFERENCE_DK) && \
    (!defined(CONFIG_CLOCK_CONTROL_NRF_K32SRC_RC) || \
     !defined(CONFIG_NRF_GRTC_TIMER_SOURCE_LFLPRC))
#error BADGE_requires_internal_RC_and_GRTC_LFLPRC
#endif

#endif
