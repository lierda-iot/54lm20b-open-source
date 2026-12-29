cmake_minimum_required(VERSION 3.20.0)
get_filename_component(OPENSDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
include("${OPENSDK_ROOT}/tools/build/ncs_kconfig_cache.cmake")
include("${OPENSDK_ROOT}/tools/build/pmic_battery.cmake")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(e_badge)
target_sources_ifdef(CONFIG_E_BADGE_GNSS_BOOT_CAPTURE app PRIVATE src/gnss/gnss_boot.c)

set(BADGE_LCD_BOARD "${CMAKE_CURRENT_SOURCE_DIR}/../lcd/src")
set(MUSIC_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/music")
set(RECORDER_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/recorder")
set(APP_LVGL_PORT "${CMAKE_CURRENT_SOURCE_DIR}/src/lvgl_port")
target_sources(app PRIVATE src/e_badge.c src/e_badge_ui.c src/e_badge_image.c src/e_badge_recorder.c src/e_badge_music.c src/e_badge_music_backend.c src/e_badge_audio.c src/e_badge_mp3_memory.c src/e_badge_album.c
    src/e_badge_gsensor.c src/gsensor/gsensor_motion.c
    src/e_badge_gnss.c src/gnss/gnss_service.c assets/fonts/e_badge_font_gnss.c
    src/friend/connection.c src/friend/exchange.c src/friend/proximity.c src/friend/channel.c
    src/album/e_badge_album_codec.c src/album/e_badge_album_png.c src/album/e_badge_album_delta.c
    src/album/e_badge_album_canvas.c src/album/e_badge_album_image.c
    src/album/e_badge_album_store.c src/album/e_badge_album_service.c
    vendor/miniz/miniz_tinfl.c
    "${MUSIC_SOURCE}/music_player_service.c" "${MUSIC_SOURCE}/music_player_store.c"
    "${MUSIC_SOURCE}/music_player_mp3.c" "${MUSIC_SOURCE}/music_player_usb.c"
    "${RECORDER_SOURCE}/audio_recorder_state.c" "${RECORDER_SOURCE}/audio_recorder_store.c"
    "${RECORDER_SOURCE}/audio_recorder_session.c" "${RECORDER_SOURCE}/audio_recorder_service.c"
    "${RECORDER_SOURCE}/audio_recorder_diagnostics.c" "${RECORDER_SOURCE}/audio_recorder_opus.c"
    "${APP_LVGL_PORT}/e_badge_display.c" "${APP_LVGL_PORT}/e_badge_panel.c"
    assets/icons/e_badge_icons_day.c assets/icons/e_badge_icons_night.c
    assets/fonts/e_badge_font_boot.c assets/fonts/e_badge_font_logo.c
    assets/fonts/e_badge_font_gsensor.c
    assets/fonts/e_badge_font_menu.c assets/fonts/e_badge_font_recorder.c assets/fonts/e_badge_font_music.c assets/fonts/e_badge_font_album.c
    "${BADGE_LCD_BOARD}/board_power.c" "${BADGE_LCD_BOARD}/lcd_board.c")
target_include_directories(app PRIVATE src src/album vendor/miniz assets/icons "${RECORDER_SOURCE}" "${MUSIC_SOURCE}" "${BADGE_LCD_BOARD}" "${APP_LVGL_PORT}")
if(CONFIG_NRF_FUEL_GAUGE AND NOT CONFIG_E_BADGE_CY572829_VERIFIED)
    message(FATAL_ERROR "Confirm CON3 pack and NTC before using a battery model")
endif()
opensdk_battery(--typec)
target_sources(app PRIVATE src/e_badge_power.c src/battery/e_badge_battery.c)
target_sources(app PRIVATE src/cat1/cat1.c src/cat1/cat1_at.c)
add_subdirectory("${OPENSDK_ROOT}/component/driver/pmic" "${CMAKE_CURRENT_BINARY_DIR}/pmic")
add_subdirectory("${OPENSDK_ROOT}/component/driver/accel" "${CMAKE_CURRENT_BINARY_DIR}/accel")
add_subdirectory("${OPENSDK_ROOT}/component/driver/gnss" "${CMAKE_CURRENT_BINARY_DIR}/gnss")
add_subdirectory("${OPENSDK_ROOT}/component/kernel" "${CMAKE_CURRENT_BINARY_DIR}/kernel")
add_subdirectory("${OPENSDK_ROOT}/component/driver/cdc_acm" "${CMAKE_CURRENT_BINARY_DIR}/cdc_acm")
add_subdirectory("${OPENSDK_ROOT}/component/driver/lcd" "${CMAKE_CURRENT_BINARY_DIR}/lcd")
target_compile_definitions(app PRIVATE AUDIO_RECORDER_EXTERNAL_BUFFER=1 MUSIC_PLAYER_EXTERNAL_DECODER=1
    MINIZ_NO_MALLOC MINIZ_NO_ZLIB_APIS MINIZ_NO_ARCHIVE_APIS MINIZ_NO_STDIO)
target_compile_definitions(app PRIVATE AUDIO_RECORDER_OPUS_COMPLEXITY=${CONFIG_AUDIO_RECORDER_OPUS_COMPLEXITY})
add_subdirectory("${OPENSDK_ROOT}/component/driver/codec" "${CMAKE_CURRENT_BINARY_DIR}/codec")
add_subdirectory("${OPENSDK_ROOT}/component/driver/tp/bl6178" "${CMAKE_CURRENT_BINARY_DIR}/bl6178")
add_subdirectory("${OPENSDK_ROOT}/component/thirdparty/lvgl" "${CMAKE_CURRENT_BINARY_DIR}/lvgl")

add_subdirectory("${OPENSDK_ROOT}/component/thirdparty/mp3" "${CMAKE_CURRENT_BINARY_DIR}/mp3")

# Route the existing libmad allocator ABI to the app's exclusive workspace.
# Vendor sources, headers and build files remain unchanged. The archive's
# default memory.c is not extracted because all allocator references are wrapped.
foreach(api malloc calloc free heap_used heap_peak)
    zephyr_ld_options("-Wl,--wrap=opensdk_mad_${api}")
endforeach()

# Portable fixed-point Opus, scoped to this example. Vendor code stays unchanged.
add_subdirectory("${OPENSDK_ROOT}/component/thirdparty/opus" "${CMAKE_CURRENT_BINARY_DIR}/opus")
target_link_libraries(app PRIVATE opensdk_opus)

# Keep GC9B72 RGB mode and zero-copy wire-order writes local to this application.
zephyr_ld_options("-Wl,--wrap=liot_lcd_init_ex")
set_source_files_properties(src/album/e_badge_album_codec.c src/album/e_badge_album_canvas.c
    src/album/e_badge_album_delta.c
    "${APP_LVGL_PORT}/e_badge_panel.c" PROPERTIES COMPILE_OPTIONS "-O2")
