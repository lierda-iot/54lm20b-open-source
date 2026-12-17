cmake_minimum_required(VERSION 3.20.0)
get_filename_component(OPENSDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../.." ABSOLUTE)
include("${OPENSDK_ROOT}/tools/build/ncs_kconfig_cache.cmake")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(badge_gesture_application)

target_include_directories(app PRIVATE src)
target_sources(app PRIVATE
    src/main.c
    src/da228ec.c
    src/model_adapter.c
    src/gesture.c
    src/ble_result.c
    src/usb_result.c
    src/nrf_edgeai_generated/nrf_edgeai_user_model.c)

target_include_directories(app PRIVATE ../common)
target_sources(app PRIVATE ../common/gesture_adv.c ../common/orientation_dial.c ../common/dial_face.c)
add_subdirectory("${OPENSDK_ROOT}/component/driver/lcd" "${CMAKE_CURRENT_BINARY_DIR}/lcd")
