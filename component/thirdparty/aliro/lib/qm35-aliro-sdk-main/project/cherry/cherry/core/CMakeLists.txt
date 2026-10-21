# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

include_guard(GLOBAL)

add_library(cherry_core INTERFACE)
target_include_directories(cherry_core INTERFACE include)

add_library(cherry_core_impl)

add_subdirectory(src/uci_client)

target_include_directories(
  cherry_core_impl
  PRIVATE src/uci_client/
  PUBLIC include ../fira/include ../ccc/include ../radar/include
)

target_sources(
  cherry_core_impl PRIVATE src/cherry.c src/cherry_calib_mut.c src/cherry_session.c
                           src/cherry_session_manager.c src/cherry_thread.c src/cherry
)
if(CONFIG_Q_CHERRY_IMPL_ZEPHYR)
  target_sources(cherry_core_impl PRIVATE src/cherry_uci_transport_qmutils.c)
else()
  target_sources(cherry_core_impl PRIVATE src/cherry_uci_transport.c)
endif()

target_link_libraries(cherry_core INTERFACE qosal cherry_core_impl)

target_link_libraries(
  cherry_core_impl
  PUBLIC qosal
  PRIVATE cherry_uci_core_client
)

if(BUILD_SHARED_LIBS)
  install(TARGETS cherry_core_impl LIBRARY)
endif()
