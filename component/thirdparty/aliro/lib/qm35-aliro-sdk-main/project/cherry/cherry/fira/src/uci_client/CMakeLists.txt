# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

include_guard(GLOBAL)

set(CHERRY_UCI_FIRA_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/. ../)

add_library(cherry_uci_fira_client cherry_fira_client.c cherry_fira_diagnostics_client.c)

target_include_directories(
  cherry_uci_fira_client
  PRIVATE ${CHERRY_UCI_FIRA_INCLUDE_DIRECTORIES} ../../../core/src/ ../../../core/src/uci_client/
  PUBLIC ../../include ../../../core/include
)

target_link_libraries(cherry_uci_fira_client PUBLIC qosal uci)

if(BUILD_SHARED_LIBS)
  install(TARGETS cherry_uci_fira_client LIBRARY)
endif()
