target_sources(app PRIVATE core/main.c)
if(CONFIG_OPENSDK_TIME)
    target_sources(app PRIVATE lierda_api/liot_time/watch_clock.c)
    target_include_directories(app PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/lierda_api/liot_time")
endif()

if(CONFIG_OPENSDK_CODEC)
    target_sources(app PRIVATE
        lierda_api/liot_codec/liot_codec.c
        port/zephyr/liot_codec_port.c)
    target_include_directories(app PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/lierda_api/liot_codec"
        "${CMAKE_CURRENT_SOURCE_DIR}/port/zephyr"
        "${CMAKE_CURRENT_SOURCE_DIR}/../driver/codec/inc")
endif()

if(CONFIG_OPENSDK_CDC_ACM)
    target_sources(app PRIVATE port/zephyr/liot_cdc_acm_port.c)
    target_include_directories(app PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/port/zephyr"
        "${CMAKE_CURRENT_SOURCE_DIR}/../driver/cdc_acm")
endif()

if(CONFIG_OPENSDK_LOG)
    target_sources(app PRIVATE lierda_api/liot_log/liot_log.c)
    target_sources_ifdef(CONFIG_OPENSDK_LOG_ZEPHYR_BACKEND app PRIVATE
        lierda_api/liot_log/liot_log_zephyr.c)
    target_include_directories(app PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/lierda_api/liot_log")
endif()
