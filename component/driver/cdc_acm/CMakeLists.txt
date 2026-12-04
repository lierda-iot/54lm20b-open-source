target_sources(app PRIVATE liot_cdc_acm.c)
target_include_directories(app PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../kernel/port/zephyr")
