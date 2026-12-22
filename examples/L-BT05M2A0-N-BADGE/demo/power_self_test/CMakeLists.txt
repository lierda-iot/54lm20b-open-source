cmake_minimum_required(VERSION 3.20.0)
get_filename_component(OPENSDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
include("${OPENSDK_ROOT}/tools/build/ncs_kconfig_cache.cmake")
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(badge_power_self_test)

# 只复用 PMIC 采样与判定头文件，避免链接模组供电或联网代码。
target_include_directories(app PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../cat1_ppp_websocket/src")
target_sources(app PRIVATE src/main.c)
