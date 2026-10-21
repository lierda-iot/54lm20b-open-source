# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

include_guard(GLOBAL)

add_library(cherry_proxy INTERFACE)
target_include_directories(cherry_proxy INTERFACE include)

add_library(cherry_proxy_impl)

add_subdirectory(src/uci_client)

target_include_directories(
  cherry_proxy_impl
  PRIVATE src/uci_client/ ../core/src/ ../core/src/uci_client/
  PUBLIC include ../core/include
)

target_sources(cherry_proxy_impl PRIVATE src/cherry_proxy.c)

target_link_libraries(cherry_proxy INTERFACE qosal cherry_proxy_impl)

target_link_libraries(
  cherry_proxy_impl
  PUBLIC qosal
  PRIVATE cherry_uci_proxy_client cherry_core_impl
)

if(BUILD_SHARED_LIBS)
  install(TARGETS cherry_proxy_impl LIBRARY)
endif()
