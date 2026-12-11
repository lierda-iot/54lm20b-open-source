target_include_directories(app PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/inc"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../kernel/lierda_api/liot_codec")
if(CONFIG_OPENSDK_CODEC_ES8311)
    target_sources(app PRIVATE src/liot_codecDev_ES8311.c)
endif()
if(CONFIG_OPENSDK_CODEC_ES8374)
    target_sources(app PRIVATE src/liot_codecDev_ES8374.c)
endif()
if(CONFIG_OPENSDK_CODEC_ES8375)
    target_sources(app PRIVATE src/liot_codecDev_ES8375.c)
endif()
