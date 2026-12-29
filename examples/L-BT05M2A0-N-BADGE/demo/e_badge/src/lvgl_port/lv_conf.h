#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>

#define LV_COLOR_DEPTH 16
#define LV_COLOR_16_SWAP 0
/* Allow the boot wordmark's temporary zoom layer. LCD output stays opaque RGB565. */
#define LV_COLOR_SCREEN_TRANSP 1
#define LV_MEM_CUSTOM 0
#ifdef CONFIG_E_BADGE_GNSS_BOOT_CAPTURE
/* Reserve 4 KiB for the diagnostic UART snapshot. */
#define LV_MEM_SIZE (60U * 1024U)
#else
#define LV_MEM_SIZE (64U * 1024U)
#endif
#define LV_DISP_DEF_REFR_PERIOD 16
#define LV_INDEV_DEF_READ_PERIOD 10
#define LV_TICK_CUSTOM 1
#define LV_TICK_CUSTOM_INCLUDE <zephyr/kernel.h>
#define LV_TICK_CUSTOM_SYS_TIME_EXPR (k_uptime_get_32())
#define LV_DPI_DEF 130
/* Cache decoder metadata only; RLE pixels still decode into one line. */
#define LV_IMG_CACHE_DEF_SIZE 4
#define LV_USE_LOG 1
#define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
#define LV_LOG_PRINTF 1
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_32 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14
#define LV_USE_LABEL 1
#define LV_USE_BTN 1
#define LV_USE_BAR 1
#define LV_BUILD_EXAMPLES 0

#endif
