# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.20)

include_guard(GLOBAL)

set(CHERRY_TOP ${CMAKE_CURRENT_SOURCE_DIR}/..)

if(NOT CONFIG_Q_ALIRO_DISAMBIGUATION)
  # aliro_disambiguation is disabled, ignore the rest of the file
  return()
else()
  message("Build Aliro disambiguation")
endif()

project(aliro_disambiguation LANGUAGES C)

set(CMAKE_C_STANDARD 11)

set(ALIRO_DISAMBIGUATION_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/include)
set(ALIRO_DISAMBIGUATION_PRIVATE_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/src)

set(ALIRO_DISAMBIGUATION_SOURCES src/aliro_disambiguation.c)

# Zephyr build.
if(COMMAND zephyr_library_named)
  # Zephyr build: compile from source or import pre-compiled library.

  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src")
    # Compile from source
    zephyr_library_named(aliro_disambiguation)
    zephyr_library_sources(${ALIRO_DISAMBIGUATION_SOURCES})

    zephyr_include_directories(${ALIRO_DISAMBIGUATION_INCLUDE_DIRECTORIES})
    zephyr_library_include_directories(${ALIRO_DISAMBIGUATION_PRIVATE_INCLUDE_DIRECTORIES})
    zephyr_library_link_libraries(qosal m)
  else()
    # Use pre-compiled library from architecture-specific subdirectory
    if(CONFIG_CPU_CORTEX_M4)
      set(ARCH_DIR "Cortex_M4")
    elseif(CONFIG_CPU_CORTEX_M33)
      set(ARCH_DIR "Cortex_M33")
    else()
      message(FATAL_ERROR "Unsupported architecture for aliro_disambiguation precompiled library")
    endif()

    set(PRECOMPILED_LIB ${CMAKE_CURRENT_SOURCE_DIR}/lib/${ARCH_DIR}/libaliro_disambiguation.a)
    if(NOT EXISTS "${PRECOMPILED_LIB}")
      message(FATAL_ERROR "Precompiled library not found at ${PRECOMPILED_LIB}")
    endif()

    zephyr_library_import(aliro_disambiguation ${PRECOMPILED_LIB})
    zephyr_include_directories(${ALIRO_DISAMBIGUATION_INCLUDE_DIRECTORIES})
    zephyr_library_link_libraries(qosal m)
  endif()

  # Standard CMake build.
else()
  # Non-Zephyr build, but still relying on Kconfig.
  add_library(aliro_disambiguation)

  # add_subdirectory(${CHERRY_TOP}/qosal/ qosal)

  target_link_libraries(aliro_disambiguation PUBLIC qosal m)
  target_include_directories(
    aliro_disambiguation
    PUBLIC ${ALIRO_DISAMBIGUATION_INCLUDE_DIRECTORIES}
    PRIVATE ${ALIRO_DISAMBIGUATION_PRIVATE_INCLUDE_DIRECTORIES}
  )

  target_sources(aliro_disambiguation PRIVATE ${ALIRO_DISAMBIGUATION_SOURCES})
endif()
