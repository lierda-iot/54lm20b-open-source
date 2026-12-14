cmake_minimum_required(VERSION 3.20.0)
get_filename_component(OPENSDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
include("${OPENSDK_ROOT}/tools/build/ncs_kconfig_cache.cmake")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(e_badge)

set(BADGE_LCD_BOARD "${CMAKE_CURRENT_SOURCE_DIR}/../lcd/src")
set(RECORDER_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/../audio_recorder/src")
set(APP_LVGL_PORT "${CMAKE_CURRENT_SOURCE_DIR}/src/lvgl_port")
target_sources(app PRIVATE src/e_badge.c src/e_badge_ui.c src/e_badge_image.c src/e_badge_recorder.c
    "${RECORDER_SOURCE}/audio_recorder_state.c" "${RECORDER_SOURCE}/audio_recorder_store.c"
    "${RECORDER_SOURCE}/audio_recorder_session.c" "${RECORDER_SOURCE}/audio_recorder_service.c"
    "${RECORDER_SOURCE}/audio_recorder_diagnostics.c"
    "${APP_LVGL_PORT}/e_badge_display.c" assets/icons/e_badge_icons_day.c assets/icons/e_badge_icons_night.c
    assets/fonts/e_badge_font_menu.c assets/fonts/e_badge_font_recorder.c
    "${BADGE_LCD_BOARD}/board_power.c" "${BADGE_LCD_BOARD}/lcd_board.c")
target_include_directories(app PRIVATE src assets/icons "${RECORDER_SOURCE}" "${BADGE_LCD_BOARD}" "${APP_LVGL_PORT}")
add_subdirectory("${OPENSDK_ROOT}/component/kernel" "${CMAKE_CURRENT_BINARY_DIR}/kernel")
add_subdirectory("${OPENSDK_ROOT}/component/driver/cdc_acm" "${CMAKE_CURRENT_BINARY_DIR}/cdc_acm")
add_subdirectory("${OPENSDK_ROOT}/component/driver/lcd" "${CMAKE_CURRENT_BINARY_DIR}/lcd")
target_compile_definitions(app PRIVATE AUDIO_RECORDER_EXTERNAL_BUFFER=1)
add_subdirectory("${OPENSDK_ROOT}/component/driver/codec" "${CMAKE_CURRENT_BINARY_DIR}/codec")
add_subdirectory("${OPENSDK_ROOT}/component/driver/tp/bl6178" "${CMAKE_CURRENT_BINARY_DIR}/bl6178")
add_subdirectory("${OPENSDK_ROOT}/component/thirdparty/lvgl" "${CMAKE_CURRENT_BINARY_DIR}/lvgl")
