# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

include_guard(GLOBAL)

add_library(cherry_radar INTERFACE)
target_include_directories(cherry_radar INTERFACE include)

add_library(cherry_radar_impl)

add_subdirectory(src/uci_client)

target_include_directories(
  cherry_radar_impl
  PRIVATE src/uci_client/ ../core/src/ ../core/src/uci_client/
  PUBLIC include ../core/include
)

target_sources(cherry_radar_impl PRIVATE src/cherry_radar.c)

target_link_libraries(cherry_radar INTERFACE qosal cherry_radar_impl)

target_link_libraries(
  cherry_radar_impl
  PUBLIC qosal
  PRIVATE cherry_uci_radar_client
)

if(BUILD_SHARED_LIBS)
  install(TARGETS cherry_radar_impl LIBRARY)
endif()
