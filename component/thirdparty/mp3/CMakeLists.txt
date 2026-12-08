# MP3 components used by the selected Zephyr application.
if(CONFIG_OPENSDK_LIBMAD)
    add_subdirectory(libmad-0.15.1b)
endif()
