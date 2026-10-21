# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

include_guard(GLOBAL)

set(CHERRY_UCI_CCC_PUBLIC_INCLUDE_DIRECTORIES
    ${CMAKE_CURRENT_SOURCE_DIR} ${CHERRY_LIB_TOP}/ccc/include ${CHERRY_LIB_TOP}/core/include
    ${CHERRY_LIB_TOP}/fira/include
)

set(CHERRY_UCI_CCC_PRIVATE_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/..
                                               ${CHERRY_LIB_TOP}/core/src/uci_client
)

set(CHERRY_UCI_CCC_SOURCES cherry_ccc_client.c)

set(CHERRY_UCI_CCC_FLAGS "")

if(NOT _CONFIG_Q_VENDOR_EXT_DISABLED)
  include(${CHERRY_TOP}/vendor1/cherry/src/uci_client/CMakeLists.txt OPTIONAL)
endif()

add_library(cherry_uci_ccc_client ${CHERRY_UCI_CCC_SOURCES})

target_include_directories(
  cherry_uci_ccc_client
  PRIVATE ${CHERRY_UCI_CCC_PRIVATE_INCLUDE_DIRECTORIES}
  PUBLIC ${CHERRY_UCI_CCC_PUBLIC_INCLUDE_DIRECTORIES}
)

target_compile_definitions(cherry_uci_ccc_client PUBLIC ${CHERRY_UCI_CCC_FLAGS})

target_link_libraries(cherry_uci_ccc_client PUBLIC qosal uci)

if(BUILD_SHARED_LIBS)
  install(TARGETS cherry_uci_ccc_client LIBRARY)
endif()
