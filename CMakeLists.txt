cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(dzbj_demo)

# --- LVGL 8.3.9 (external, bypass Zephyr built-in LVGL module) ---
set(LVGL_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lvgl)

file(GLOB_RECURSE LVGL_CORE_SRCS ${LVGL_DIR}/src/*.c)

# GUI Guider generated UI code
file(GLOB GENERATED_SRCS
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/guider_fonts/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/images/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/watch_earth_2015/*.c
)

# Application code. Keep the hardware test build independent of the large
# LVGL/generated source set so it remains a small and fast smoke-test image.
if(CONFIG_APP_SQSPI_TEST)
    target_sources(app PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/main.c
        ${CMAKE_CURRENT_SOURCE_DIR}/src/sqspi_test.c
    )
else()
    file(GLOB_RECURSE APP_SRCS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.c)
    target_sources(app PRIVATE
        ${APP_SRCS}
        ${LVGL_CORE_SRCS}
    )
    if(NOT CONFIG_APP_LVGL_TRIAL)
        target_sources(app PRIVATE ${GENERATED_SRCS})
    else()
        target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/generated/images/_watch_360x360.c)
    endif()
endif()

target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${LVGL_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/generated
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/watch_earth_2015
)

target_compile_definitions(app PRIVATE
    LV_CONF_INCLUDE_SIMPLE
)
