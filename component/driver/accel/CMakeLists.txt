set(ACCEL_KERNEL "${CMAKE_CURRENT_LIST_DIR}/../../kernel")
target_sources(app PRIVATE da228ec.c "${ACCEL_KERNEL}/port/zephyr/liot_accel_port.c")
target_include_directories(app PRIVATE
    "${ACCEL_KERNEL}/lierda_api/liot_accel" "${ACCEL_KERNEL}/port/zephyr")
