cmake_minimum_required(VERSION 3.20.0)
get_filename_component(OPENSDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
include("${OPENSDK_ROOT}/tools/build/ncs_kconfig_cache.cmake")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(badge_accel_monitor)

set(APP_LVGL_PORT "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_sources(app PRIVATE
    src/main.c
    src/da228ec.c
    src/accel_display.c
    src/usb_telemetry.c)
add_subdirectory("${OPENSDK_ROOT}/component/driver/lcd" "${CMAKE_CURRENT_BINARY_DIR}/lcd")
add_subdirectory("${OPENSDK_ROOT}/component/thirdparty/lvgl" "${CMAKE_CURRENT_BINARY_DIR}/lvgl")
