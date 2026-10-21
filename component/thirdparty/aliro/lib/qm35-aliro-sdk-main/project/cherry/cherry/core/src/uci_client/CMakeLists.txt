# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

include_guard(GLOBAL)

set(CHERRY_UCI_CORE_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/. ../)

add_library(
  cherry_uci_core_client cherry_calib_client.c cherry_core_client.c cherry_session_client.c
                         cherry_session_diagnostic_client.c
)

target_include_directories(
  cherry_uci_core_client
  PRIVATE ${CHERRY_UCI_CORE_INCLUDE_DIRECTORIES}
  PUBLIC ../../include ../../../fira/include ../../../ccc/include ../../../radar/include
)

target_link_libraries(cherry_uci_core_client PUBLIC qosal uci)

if(BUILD_SHARED_LIBS)
  install(TARGETS cherry_uci_core_client LIBRARY)
endif()
