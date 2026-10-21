# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

include_guard(GLOBAL)

add_library(cherry_fira INTERFACE)
target_include_directories(cherry_fira INTERFACE include)

add_library(cherry_fira_impl)

add_subdirectory(src/uci_client)

target_include_directories(
  cherry_fira_impl
  PRIVATE src/uci_client/ ../core/src/ ../core/src/uci_client/
  PUBLIC include ../core/include
)

target_sources(cherry_fira_impl PRIVATE src/cherry_fira.c)

target_link_libraries(cherry_fira INTERFACE qosal cherry_fira_impl)

target_link_libraries(
  cherry_fira_impl
  PUBLIC qosal
  PRIVATE cherry_uci_fira_client
)

if(BUILD_SHARED_LIBS)
  install(TARGETS cherry_fira_impl LIBRARY)
endif()
