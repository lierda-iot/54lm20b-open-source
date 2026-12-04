if(CONFIG_OPENSDK_DISPLAY)
    add_subdirectory(lcd)
endif()
if(CONFIG_OPENSDK_TOUCH)
    add_subdirectory(tp/bl6178)
endif()

if(CONFIG_OPENSDK_CODEC_ES8311 OR CONFIG_OPENSDK_CODEC_ES8374)
    add_subdirectory(codec)
endif()

if(CONFIG_OPENSDK_CDC_ACM)
    add_subdirectory(cdc_acm)
endif()
