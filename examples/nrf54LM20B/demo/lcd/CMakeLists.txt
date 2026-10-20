cmake_minimum_required(VERSION 3.20.0)
get_filename_component(OPENSDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
include("${OPENSDK_ROOT}/rules/ncs_kconfig_cache.cmake")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(demo_lcd)

target_sources(app PRIVATE demo_lcd.c lcd_board.c lcd_animation.c lcd_video_bench.c
    "${OPENSDK_ROOT}/component/kernel/core/main.c")
target_include_directories(app PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
# Only the display driver: no LVGL, touch driver or software clock.
add_subdirectory("${OPENSDK_ROOT}/component/driver/lcd" "${CMAKE_CURRENT_BINARY_DIR}/lcd")
