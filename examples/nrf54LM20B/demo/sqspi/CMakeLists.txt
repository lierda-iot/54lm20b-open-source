cmake_minimum_required(VERSION 3.20.0)
get_filename_component(OPENSDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
include("${OPENSDK_ROOT}/rules/ncs_kconfig_cache.cmake")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(demo_sqspi)
target_include_directories(app PRIVATE inc)
target_sources(app PRIVATE src/user_main.c src/sqspi_test.c
    "${OPENSDK_ROOT}/component/kernel/core/main.c")
