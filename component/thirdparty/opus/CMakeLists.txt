# Keep vendor code and its build files unchanged. Only e_badge opts into this target.
include(${CMAKE_CURRENT_LIST_DIR}/sources.cmake)
add_library(opensdk_opus STATIC ${OPENSDK_OPUS_SOURCES})
target_include_directories(opensdk_opus PUBLIC opus-1.4/include PRIVATE
    opus-1.4 opus-1.4/celt opus-1.4/silk opus-1.4/silk/fixed)
target_compile_definitions(opensdk_opus PRIVATE OPUS_BUILD FIXED_POINT=1
    DISABLE_FLOAT_API NONTHREADSAFE_PSEUDOSTACK HAVE_LRINT HAVE_LRINTF)
if(TARGET zephyr_interface)
    target_link_libraries(opensdk_opus PUBLIC zephyr_interface)
    # Upstream uses GNU void-pointer arithmetic in its pseudo-stack and has
    # constant expressions with mixed float/double types. Scope this to vendor.
    # Per-source flags follow Zephyr's inherited -Os/-Wdouble-promotion flags.
    set_property(SOURCE ${OPENSDK_OPUS_SOURCES} APPEND PROPERTY COMPILE_OPTIONS
        -O2 -fstack-usage -fcallgraph-info=su -Wno-pointer-arith -Wno-double-promotion)
endif()
