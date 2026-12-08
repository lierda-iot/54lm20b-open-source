add_library(opensdk_libmad STATIC
            src/bit.c src/fixed.c src/frame.c src/huffman.c src/layer12.c src/layer3.c
            src/stream.c src/synth.c src/timer.c src/version.c src/memory.c)
target_link_libraries(opensdk_libmad PUBLIC zephyr_interface)
target_include_directories(opensdk_libmad PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(app PRIVATE opensdk_libmad)
# The reference library uses signed shifts and wraparound in its fixed-point DSP.
target_compile_options(opensdk_libmad PRIVATE -fwrapv)
