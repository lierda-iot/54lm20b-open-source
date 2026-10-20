target_sources(app PRIVATE src/gc9b72.c)
target_include_directories(app PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/inc")

if(CONFIG_OPENSDK_LCD_FREQ_HZ GREATER 32000000)
    if(NOT CONFIG_SOC_SERIES_NRF54L OR CONFIG_TRUSTED_EXECUTION_NONSECURE
       OR NOT CONFIG_MSPI_NRF_SQSPI)
        message(FATAL_ERROR "LCD 64 MHz adaptation requires a secure nRF54L build")
    endif()
    if(NOT CONFIG_OPENSDK_LCD_FREQ_HZ EQUAL 64000000)
        message(FATAL_ERROR "LCD rates above 32 MHz must be exactly 64000000 Hz")
    endif()
    # Adjust the public nrfx configuration at the MSPI -> nrfx boundary.
    # Keep the installed NCS sources untouched and retain its PM/locking path.
    target_sources(app PRIVATE src/nrf_sqspi_64mhz.c)
    target_include_directories(app PRIVATE
        "${ZEPHYR_NRFXLIB_MODULE_DIR}/softperipheral/sQSPI/include")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/nrf_sqspi_64mhz.c"
        TARGET_DIRECTORY app PROPERTIES
        COMPILE_DEFINITIONS "NRF_SQSPI_MAX_NUM_DATA_LINES=4")
    zephyr_ld_options(-Wl,--wrap=nrf_sqspi_dev_cfg)
endif()
