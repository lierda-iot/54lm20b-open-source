# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

include_guard(GLOBAL)

get_filename_component(CHERRY_LIB_TOP ${CMAKE_CURRENT_SOURCE_DIR}/.. ABSOLUTE)
set(CHERRY_TOP ${CHERRY_LIB_TOP}/..)

# Include directories for the CCC interface lib
set(CHERRY_CCC_INCLUDE_DIRS include)

# Cherry CCC impl client will need headers defined in core/include
set(CHERRY_CCC_IMPL_PUBLIC_INCLUDE_DIRS ${CHERRY_LIB_TOP}/core/include)

# Private include directories CCC implementation lib src and src/uci_client have some _priv headers,
# so does core/
set(CHERRY_CCC_IMPL_PRIVATE_INCLUDE_DIRS src src/uci_client ${CHERRY_LIB_TOP}/core/src/
                                         ${CHERRY_LIB_TOP}/core/src/uci_client
)
# Source files for CCC implementation lib
set(CHERRY_CCC_IMPL_SOURCES src/cherry_ccc.c)

if(NOT _CONFIG_Q_VENDOR_EXT_DISABLED)
  # Include vendor specific CCC extensions if present which will update source and include vars
  # defined above.
  include(${CHERRY_TOP}/vendor1/cherry/CMakeLists.txt OPTIONAL)
endif()

add_library(cherry_ccc INTERFACE)

target_include_directories(cherry_ccc INTERFACE ${CHERRY_CCC_INCLUDE_DIRS})

add_library(cherry_ccc_impl)

add_subdirectory(src/uci_client)

target_include_directories(
  cherry_ccc_impl
  PRIVATE ${CHERRY_CCC_IMPL_PRIVATE_INCLUDE_DIRS}
  PUBLIC ${CHERRY_CCC_IMPL_PUBLIC_INCLUDE_DIRS}
)

target_sources(cherry_ccc_impl PRIVATE ${CHERRY_CCC_IMPL_SOURCES})

target_link_libraries(cherry_ccc INTERFACE qosal cherry_ccc_impl)

target_link_libraries(
  cherry_ccc_impl
  PUBLIC qosal
  PRIVATE cherry_uci_ccc_client
)

if(BUILD_SHARED_LIBS)
  install(TARGETS cherry_ccc_impl LIBRARY)
endif()
