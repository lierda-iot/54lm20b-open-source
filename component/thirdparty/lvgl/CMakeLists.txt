# Existing external LVGL 8.3.10; never compile Zephyr's LVGL alongside it.
if(CONFIG_LVGL)
    message(FATAL_ERROR "OpenSDK external LVGL and CONFIG_LVGL cannot both be enabled")
endif()
file(GLOB_RECURSE OPENSDK_LVGL_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c")
target_sources(app PRIVATE ${OPENSDK_LVGL_SOURCES})
target_include_directories(app PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/.." "${APP_LVGL_PORT}")
target_compile_definitions(app PRIVATE LV_CONF_INCLUDE_SIMPLE)
