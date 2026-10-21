# ~~~
# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
# ~~~

cmake_minimum_required(VERSION 3.20)

include_guard(GLOBAL)

if(EXISTS ${CMAKE_CURRENT_LIST_DIR}/../tools/cmake)
  list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_LIST_DIR}/../tools/cmake)
elseif(EXISTS ${CMAKE_CURRENT_LIST_DIR}/../../tools/cmake)
  list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_LIST_DIR}/../../tools/cmake)
endif()
include(helpers)

# Check if qosal is already defined in the project
if(NOT TARGET qosal)
  # If qosal is not defined, we need to add the subdirectory
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../qosal)
    # Use relative qosal path
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../qosal ${CMAKE_BINARY_DIR}/deps/qosal)
  elseif(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../../qosal)
    # Use relative qosal path from parent directory
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../qosal ${CMAKE_BINARY_DIR}/qosal)
  endif()
endif()

# Declares the interface alone.
add_library(aoa_algorithm INTERFACE)
target_include_directories(aoa_algorithm INTERFACE include)
target_link_libraries(aoa_algorithm INTERFACE qosal_itf)

target_include_directories(
  aoa_algorithm INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
                          $<INSTALL_INTERFACE:include>
)
target_sources(aoa_algorithm INTERFACE include include/aoa_algorithm.h)

if(CONFIG_Q_AOA_ALGORITHM_IMPL_ZEPHYR)
  zephyr_library_named(aoa_algorithm_impl)
  zephyr_library_sources(src/aoa_algorithm.c src/npz_converter.c)
  zephyr_include_directories(include)
  zephyr_library_link_libraries(qosal)
else()
  if(NOT CONFIG_Q_AOA_ALGORITHM)
    # aoa_algorithm is disabled, use interface-only
    add_library(aoa_algorithm_impl INTERFACE)
    target_link_libraries(aoa_algorithm_impl INTERFACE aoa_algorithm)

    # No implementation needed
  elseif(CONFIG_Q_AOA_ALGORITHM_IMPL_DEFAULT)
    add_library(aoa_algorithm_impl STATIC EXCLUDE_FROM_ALL src/aoa_algorithm.c src/npz_converter.c)
    target_link_libraries(aoa_algorithm_impl PUBLIC aoa_algorithm qosal)
    target_include_directories(aoa_algorithm_impl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    if(BUILD_SHARED_LIBS)
      install(TARGETS aoa_algorithm_impl LIBRARY)
    endif()

  elseif(CONFIG_Q_AOA_ALGORITHM_IMPL_GMOCK)
    add_library(aoa_algorithm_impl STATIC EXCLUDE_FROM_ALL src/aoa_algorithm.c src/npz_converter.c)
    target_link_libraries(aoa_algorithm_impl PUBLIC aoa_algorithm qosal)
    target_include_directories(aoa_algorithm_impl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_subdirectory(extras/mocks)

  else()
    message(FATAL_ERROR "Unknown implementation for aoa_algorithm")
  endif()
endif()

get_property(
  targets
  DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  PROPERTY BUILDSYSTEM_TARGETS
)

qorvo_install_target(aoa_algorithm)
qorvo_install_target(aoa_algorithm_impl)
