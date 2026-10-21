cmake_minimum_required(VERSION 3.20.0)
get_filename_component(OPENSDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
include("${OPENSDK_ROOT}/rules/ncs_kconfig_cache.cmake")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(demo_dzbj)

set(APP_LVGL_PORT "${CMAKE_CURRENT_SOURCE_DIR}/src/lvgl_port")
add_subdirectory("${OPENSDK_ROOT}/component" "${CMAKE_CURRENT_BINARY_DIR}/opensdk")
target_include_directories(app PRIVATE src src/ui "${APP_LVGL_PORT}"
    src/ui/generated src/ui/watch_earth_2015)
target_sources(app PRIVATE src/user_main.c src/lcd_board.c
    src/lvgl_port/sdk_lvgl_display.c src/lvgl_port/sdk_lvgl_touch.c)
if(CONFIG_APP_LVGL_TRIAL)
    target_sources(app PRIVATE src/ui/trial_ui.c src/ui/image_menu.c
        assets/generated/images/_watch_360x360.c
        assets/generated/images_opt/_baji_360x360.c
        assets/generated/images_opt/_attitude_360x360.c
        assets/generated/images_opt/_salary_360x360.c
        assets/generated/images_opt/_positioning_360x360.c
        assets/generated/images_opt/_mp3_360x360.c)
else()
    # Retain the optional legacy GUI without mixing its resources with drivers.
    file(GLOB LEGACY_UI_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/generated/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/watch_earth_2015/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/generated/guider_fonts/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/generated/images/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/watch_earth_2015/*.c")
    target_sources(app PRIVATE ${LEGACY_UI_SOURCES})
endif()
