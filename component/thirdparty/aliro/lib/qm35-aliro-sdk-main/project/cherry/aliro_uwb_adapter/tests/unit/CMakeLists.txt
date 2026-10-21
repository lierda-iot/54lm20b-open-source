# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.20)

project(aliro_uwb_adapter_utests LANGUAGES C CXX)

set(CHERRY_TOP ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
set(CMAKE_MODULE_PATH ${CHERRY_TOP}/tools/cmake)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

include(CTest)
include(GoogleTest)

set(CONFIG_QOSAL_IMPL_GMOCK 1)
set(CONFIG_Q_CHERRY_IMPL_GMOCK 1)
set(CONFIG_Q_ALIRO_UWB_ADAPTER 1)
set(CONFIG_Q_ALIRO_UWB_ADAPTER_IMPL_DEFAULT 1)

# This test suite only tests the default implementation of aliro_uwb_adapter. even if vendor
# specific extensions are present. They will be tested by their own test suite.
set(_CONFIG_Q_VENDOR_EXT_DISABLED
    ON
    CACHE INTERNAL "Disable vendor extensions for aliro_uwb_adapter utests"
)

if(NOT TARGET gtest)
  add_subdirectory(${CHERRY_TOP}/deps/googletest gtest)
endif()

add_subdirectory(${CHERRY_TOP}/aliro_uwb_adapter/ aliro_uwb_adapter)

add_executable(aliro_uwb_adapter_utests)

set(ALIRO_UWB_ADAPTER_TEST_SOURCES
    src/test_aliro_uwb_adapter.cc src/test_aliro_uwb_session.cc src/test_aliro_uwb_msg_builder.cc
    src/test_aliro_uwb_msg_parser.cc
)

set(ALIRO_UWB_ADAPTER_TEST_PRIVATE_INCLUDE_DIRS src ${CHERRY_TOP}/aliro_uwb_adapter/src)

target_sources(aliro_uwb_adapter_utests PRIVATE ${ALIRO_UWB_ADAPTER_TEST_SOURCES})

target_include_directories(
  aliro_uwb_adapter_utests PRIVATE ${ALIRO_UWB_ADAPTER_TEST_PRIVATE_INCLUDE_DIRS}
)

target_link_libraries(aliro_uwb_adapter_utests PRIVATE aliro_uwb_adapter gmock_main gtest gmock)

gtest_discover_tests(aliro_uwb_adapter_utests EXTRA_ARGS "$ENV{TESTARGS}")

if(ENABLE_TEST_COVERAGE)
  include(Coverage)
  target_coverage(aliro_uwb_adapter_utests)
  target_coverage(aliro_uwb_adapter)
  add_coverage(NAME aliro_uwb_adapter_utests GTEST_JUNIT)
else()
  include(Sanitize)
  target_sanitize(aliro_uwb_adapter_utests)
endif()
