cmake_minimum_required(VERSION 3.20.0)
get_filename_component(OPENSDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
include("${OPENSDK_ROOT}/tools/build/ncs_kconfig_cache.cmake")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(badge_audio_recorder)

set(BADGE_LCD_BOARD "${CMAKE_CURRENT_SOURCE_DIR}/../lcd/src")
set(APP_LVGL_PORT "${CMAKE_CURRENT_SOURCE_DIR}/src/lvgl_port")
target_sources(app PRIVATE src/audio_recorder.c src/audio_recorder_ui.c src/audio_recorder_state.c
    src/audio_recorder_store.c src/audio_recorder_session.c src/audio_recorder_service.c
    src/audio_recorder_diagnostics.c
    assets/fonts/audio_recorder_font_title.c assets/fonts/audio_recorder_font_body.c
    assets/fonts/audio_recorder_font_time.c assets/fonts/audio_recorder_font_button.c
    "${BADGE_LCD_BOARD}/board_power.c" "${BADGE_LCD_BOARD}/lcd_board.c"
    "${APP_LVGL_PORT}/sdk_lvgl_display.c")
target_include_directories(app PRIVATE src "${BADGE_LCD_BOARD}" "${APP_LVGL_PORT}")

add_subdirectory("${OPENSDK_ROOT}/component/kernel" "${CMAKE_CURRENT_BINARY_DIR}/kernel")
add_subdirectory("${OPENSDK_ROOT}/component/driver/cdc_acm" "${CMAKE_CURRENT_BINARY_DIR}/cdc_acm")
add_subdirectory("${OPENSDK_ROOT}/component/driver/lcd" "${CMAKE_CURRENT_BINARY_DIR}/lcd")
add_subdirectory("${OPENSDK_ROOT}/component/driver/codec" "${CMAKE_CURRENT_BINARY_DIR}/codec")
add_subdirectory("${OPENSDK_ROOT}/component/driver/tp/bl6178" "${CMAKE_CURRENT_BINARY_DIR}/touch")
add_subdirectory("${OPENSDK_ROOT}/component/thirdparty/lvgl" "${CMAKE_CURRENT_BINARY_DIR}/lvgl")
