cmake_minimum_required(VERSION 3.20.0)
get_filename_component(OPENSDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
include("${OPENSDK_ROOT}/tools/build/ncs_kconfig_cache.cmake")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(demo_badge_lcd)

target_sources(app PRIVATE src/lcd_board.c src/board_power.c)
add_subdirectory("${OPENSDK_ROOT}/component/kernel" "${CMAKE_CURRENT_BINARY_DIR}/kernel")
if(CONFIG_OPENSDK_CDC_ACM)
    add_subdirectory("${OPENSDK_ROOT}/component/driver/cdc_acm"
        "${CMAKE_CURRENT_BINARY_DIR}/cdc_acm")
endif()
target_include_directories(app PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
add_subdirectory("${OPENSDK_ROOT}/component/driver/lcd" "${CMAKE_CURRENT_BINARY_DIR}/lcd")

if(CONFIG_BADGE_LCD_TOUCH_TEST)
    # Keep the watch UI/resources and LVGL port with this application.
    set(WATCH_APP "${CMAKE_CURRENT_SOURCE_DIR}")
    set(APP_LVGL_PORT "${WATCH_APP}/src/lvgl_port")
    target_sources(app PRIVATE src/badge_watch.c src/nine_point.c
        "${APP_LVGL_PORT}/sdk_lvgl_display.c"
        "${WATCH_APP}/src/ui/trial_ui.c" "${WATCH_APP}/src/ui/image_menu.c"
        "${OPENSDK_ROOT}/component/kernel/lierda_api/liot_time/watch_clock.c"
        "${WATCH_APP}/assets/generated/images/_watch_360x360.c"
        "${WATCH_APP}/assets/generated/images_opt/_baji_360x360.c"
        "${WATCH_APP}/assets/generated/images_opt/_attitude_360x360.c"
        "${WATCH_APP}/assets/generated/images_opt/_salary_360x360.c"
        "${WATCH_APP}/assets/generated/images_opt/_positioning_360x360.c"
        "${WATCH_APP}/assets/generated/images_opt/_mp3_360x360.c")
    target_include_directories(app PRIVATE "${APP_LVGL_PORT}" "${WATCH_APP}/src/ui"
        "${OPENSDK_ROOT}/component/kernel/lierda_api/liot_time")
    if(CONFIG_BADGE_TOUCH_UPDATE_FC832)
        set(OPENSDK_BL6178_BOOTLOADER ON)
    endif()
    add_subdirectory("${OPENSDK_ROOT}/component/driver/tp/bl6178"
        "${CMAKE_CURRENT_BINARY_DIR}/touch")
    add_subdirectory("${OPENSDK_ROOT}/component/thirdparty/lvgl"
        "${CMAKE_CURRENT_BINARY_DIR}/lvgl")
else()
    target_sources(app PRIVATE src/demo_lcd.c src/lcd_animation.c src/lcd_video_bench.c)
endif()
