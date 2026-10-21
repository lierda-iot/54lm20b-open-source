# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.20)

include_guard(GLOBAL)

set(CHERRY_TOP ${CMAKE_CURRENT_SOURCE_DIR}/..)

if(NOT CONFIG_Q_ALIRO_UWB_ADAPTER)
  # aliro_uwb_adapter is disabled, ignore the reset of the file
  return()
else()
  message("Build Aliro UWB adapter")
endif()

project(aliro_uwb_adapter LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

set(ALIRO_ADAPTER_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/include)
set(ALIRO_ADAPTER_PRIVATE_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/src)

set(ALIRO_ADAPTER_SOURCES src/aliro_uwb_adapter.c src/aliro_uwb_msg.c src/aliro_uwb_msg_builder.c
                          src/aliro_uwb_session.c src/aliro_uwb_msg_parser.c
)

set(ALIRO_ADAPTER_FLAGS "")

if(NOT _CONFIG_Q_VENDOR_EXT_DISABLED)
  include(${CHERRY_TOP}/vendor1/aliro_uwb_adapter/CMakeLists.txt OPTIONAL)
endif()

if(CONFIG_Q_ALIRO_UWB_ADAPTER_IMPL_ZEPHYR)
  # Zephyr build.

  zephyr_library_named(aliro_uwb_adapter)
  zephyr_library_sources(${ALIRO_ADAPTER_SOURCES})

  zephyr_include_directories(${ALIRO_ADAPTER_INCLUDE_DIRECTORIES})
  zephyr_include_directories(${CHERRY_TOP}/cherry/core/include)
  zephyr_include_directories(${CHERRY_TOP}/cherry/ccc/include)
  zephyr_library_include_directories(${ALIRO_ADAPTER_PRIVATE_INCLUDE_DIRECTORIES})
  zephyr_library_link_libraries(qosal cherry_core cherry_ccc)
  zephyr_compile_definitions(${ALIRO_ADAPTER_FLAGS})
elseif(CONFIG_Q_ALIRO_UWB_ADAPTER_IMPL_DEFAULT)
  # aliro_uwb_adapter implementation library.
  add_library(aliro_uwb_adapter)

  add_subdirectory(${CHERRY_TOP}/qosal/ qosal)
  add_subdirectory(${CHERRY_TOP}/cherry/ cherry)

  target_link_libraries(aliro_uwb_adapter PUBLIC qosal cherry_core cherry_ccc)
  target_include_directories(
    aliro_uwb_adapter
    PUBLIC ${ALIRO_ADAPTER_INCLUDE_DIRECTORIES}
    PRIVATE ${ALIRO_ADAPTER_PRIVATE_INCLUDE_DIRECTORIES}
  )

  target_sources(aliro_uwb_adapter PRIVATE ${ALIRO_ADAPTER_SOURCES})
  target_compile_definitions(aliro_uwb_adapter PUBLIC ${ALIRO_ADAPTER_FLAGS})
endif()
