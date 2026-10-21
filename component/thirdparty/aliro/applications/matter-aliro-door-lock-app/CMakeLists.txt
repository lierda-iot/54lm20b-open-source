#
# Copyright (c) 2025 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

cmake_minimum_required(VERSION 3.20.0)

get_filename_component(DOOR_LOCK_REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
list(FIND ZEPHYR_EXTRA_MODULES "${DOOR_LOCK_REPO_ROOT}" _door_lock_repo_module_idx)
if(_door_lock_repo_module_idx EQUAL -1)
  list(PREPEND ZEPHYR_EXTRA_MODULES "${DOOR_LOCK_REPO_ROOT}")
endif()

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(door-lock-app)

add_subdirectory(src/aliro)
add_subdirectory(src/matter)

file(GLOB app_sources CONFIGURE_DEPENDS src/*.cpp)
target_sources(app PRIVATE ${app_sources})
target_include_directories(app PRIVATE src)
