# MP3 components used by the selected Zephyr application.
if(CONFIG_OPENSDK_LIBMAD)
    add_subdirectory(libmad-0.15.1b)
    # memory.c includes zephyr/kernel.h and needs the generated heap and offset headers.
    add_dependencies(opensdk_libmad zephyr_generated_headers)
endif()
