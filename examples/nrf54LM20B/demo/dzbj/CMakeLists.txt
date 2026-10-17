cmake_minimum_required(VERSION 3.20.0)
get_filename_component(OPENSDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
include("${OPENSDK_ROOT}/rules/ncs_kconfig_cache.cmake")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(demo_dzbj)

set(APP_LVGL_PORT "${CMAKE_CURRENT_SOURCE_DIR}/driver/src/lvgl")
add_subdirectory("${OPENSDK_ROOT}/component" "${CMAKE_CURRENT_BINARY_DIR}/opensdk")

if(CONFIG_APP_SQSPI_TEST)
    target_include_directories(app PRIVATE demo/inc)
    target_sources(app PRIVATE demo/src/user_main.c demo/src/sqspi_test/sqspi_test.c)
else()
    target_include_directories(app PRIVATE app/inc app/src/ui driver/inc
        "${APP_LVGL_PORT}" "${APP_LVGL_PORT}/generated"
        "${APP_LVGL_PORT}/watch_earth_2015")
    target_sources(app PRIVATE app/src/user_main.c
        driver/src/lvgl/sdk_lvgl_display.c driver/src/lvgl/sdk_lvgl_touch.c)
    if(CONFIG_APP_LVGL_TRIAL)
        target_sources(app PRIVATE app/src/ui/trial_ui.c
            driver/src/lvgl/generated/images/_watch_360x360.c)
    else()
        # Legacy generated UI resources remain available for a later migration.
        file(GLOB GENERATED_SRCS CONFIGURE_DEPENDS
            "${APP_LVGL_PORT}/generated/*.c"
            "${APP_LVGL_PORT}/generated/guider_fonts/*.c"
            "${APP_LVGL_PORT}/generated/images/*.c"
            "${APP_LVGL_PORT}/watch_earth_2015/*.c")
        target_sources(app PRIVATE ${GENERATED_SRCS})
    endif()
endif()
