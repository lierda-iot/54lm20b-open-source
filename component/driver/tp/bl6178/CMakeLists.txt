target_sources(app PRIVATE bl6178.c)
target_include_directories(app PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

# Opt-in driver capability only; enabling this never starts an update.
option(OPENSDK_BL6178_BOOTLOADER "Build manual BL6178 firmware updater" OFF)
if(OPENSDK_BL6178_BOOTLOADER)
    target_sources(app PRIVATE bl6178_bootloader.c)
    target_compile_definitions(app PRIVATE OPENSDK_BL6178_BOOTLOADER=1)
endif()
