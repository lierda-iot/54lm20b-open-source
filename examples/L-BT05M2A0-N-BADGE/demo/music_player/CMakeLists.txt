cmake_minimum_required(VERSION 3.20.0)
get_filename_component(OPENSDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
include("${OPENSDK_ROOT}/tools/build/ncs_kconfig_cache.cmake")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(badge_music_player)

set(BADGE_LCD_BOARD "${CMAKE_CURRENT_SOURCE_DIR}/../lcd/src")
set(APP_LVGL_PORT "${CMAKE_CURRENT_SOURCE_DIR}/src/lvgl_port")
target_sources(app PRIVATE
    src/music_player.c src/music_player_ui.c
    src/music_player_store.c src/music_player_mp3.c src/music_player_service.c src/music_player_usb.c
    "${APP_LVGL_PORT}/music_player_display.c"
    assets/fonts/music_player_font_title.c assets/fonts/music_player_font_song.c
    assets/fonts/music_player_font_artist.c
    "${BADGE_LCD_BOARD}/board_power.c" "${BADGE_LCD_BOARD}/lcd_board.c")
target_include_directories(app PRIVATE src "${BADGE_LCD_BOARD}" "${APP_LVGL_PORT}")
add_subdirectory("${OPENSDK_ROOT}/component/kernel" "${CMAKE_CURRENT_BINARY_DIR}/kernel")
add_subdirectory("${OPENSDK_ROOT}/component/driver/cdc_acm" "${CMAKE_CURRENT_BINARY_DIR}/cdc_acm")
add_subdirectory("${OPENSDK_ROOT}/component/driver/lcd" "${CMAKE_CURRENT_BINARY_DIR}/lcd")
add_subdirectory("${OPENSDK_ROOT}/component/thirdparty/lvgl" "${CMAKE_CURRENT_BINARY_DIR}/lvgl")

add_subdirectory("${OPENSDK_ROOT}/component/driver/tp/bl6178" "${CMAKE_CURRENT_BINARY_DIR}/bl6178")
add_subdirectory("${OPENSDK_ROOT}/component/driver/codec" "${CMAKE_CURRENT_BINARY_DIR}/codec")
add_subdirectory("${OPENSDK_ROOT}/component/thirdparty/mp3" "${CMAKE_CURRENT_BINARY_DIR}/mp3")
