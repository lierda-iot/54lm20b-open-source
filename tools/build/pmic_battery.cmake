# Watch for both addition and removal of the pack-specific PowerUP export.
file(GLOB gauge_model CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/config/CY572829-1S1P.inc")
if(gauge_model)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${gauge_model}")
    file(READ "${gauge_model}" model_text)
    foreach(field IN ITEMS temps name param_1 param_2 param_3 param_4 param_5 param_6
                           param_7 param_8 param_9 param_10 param_11 param_12)
        if(NOT model_text MATCHES "[.]${field}[ \t]*=")
            message(FATAL_ERROR "Incomplete secondary-cell model: missing .${field}")
        endif()
    endforeach()
    list(APPEND EXTRA_CONF_FILE "${CMAKE_CURRENT_SOURCE_DIR}/config/fuel_gauge.conf")
    message(STATUS "SOC: Nordic Fuel Gauge with ${gauge_model}")
else()
    message(STATUS "SOC: generic voltage curve (no CY572829-1S1P.inc)")
endif()

function(opensdk_battery)
    set(powerup_json "${CMAKE_CURRENT_SOURCE_DIR}/config/CY572829_offline.json")
    set(powerup_tool "${OPENSDK_ROOT}/tools/build/powerup_config.py")
    set(powerup_dir "${CMAKE_CURRENT_BINARY_DIR}/powerup")
    add_custom_command(OUTPUT "${powerup_dir}/powerup_config.h"
        COMMAND "${Python3_EXECUTABLE}" "${powerup_tool}" "${powerup_json}" "${powerup_dir}/powerup_config.h" ${ARGN}
        DEPENDS "${powerup_json}" "${powerup_tool}"
        VERBATIM)
    target_sources(app PRIVATE "${powerup_dir}/powerup_config.h")
    if(gauge_model AND NOT CONFIG_NRF_FUEL_GAUGE_VARIANT_SECONDARY_CELL)
        message(FATAL_ERROR "Rebuild with -Pristine to enable Nordic secondary-cell support")
    elseif(NOT gauge_model AND CONFIG_NRF_FUEL_GAUGE)
        message(FATAL_ERROR "No battery model present. Rebuild with -Pristine")
    endif()
    set(core "${OPENSDK_ROOT}/component/kernel/lierda_api/liot_pmic/battery")
    target_include_directories(app PRIVATE "${core}" "${powerup_dir}" config)
    target_sources(app PRIVATE "${core}/charger.c" "${core}/battery_gauge.c"
        "${core}/battery_power.c" "${core}/battery_diagnostics.c")
endfunction()
