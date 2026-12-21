if(NOT CONFIG_OPENSDK_PMIC_NPM1300)
    message(FATAL_ERROR "The startup power key requires CONFIG_OPENSDK_PMIC_NPM1300")
endif()
set(OPENSDK_PMIC_KERNEL "${CMAKE_CURRENT_LIST_DIR}/../../kernel")
target_sources(app PRIVATE src/liot_pmic_npm1300.c
    src/liot_pmic_battery.c
    "${OPENSDK_PMIC_KERNEL}/port/zephyr/liot_pmic_port.c")
target_include_directories(app PRIVATE
    "${OPENSDK_PMIC_KERNEL}/lierda_api/liot_pmic" "${OPENSDK_PMIC_KERNEL}/port/zephyr")
