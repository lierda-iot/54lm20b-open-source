set(GNSS_KERNEL "${CMAKE_CURRENT_LIST_DIR}/../../kernel")
target_sources(app PRIVATE c1161w.c nmea_parser.c "${GNSS_KERNEL}/port/zephyr/liot_gnss_port.c")
target_include_directories(app PRIVATE
    "${GNSS_KERNEL}/lierda_api/liot_gnss" "${GNSS_KERNEL}/port/zephyr")
