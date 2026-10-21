# ~~~
# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
# ~~~

cmake_minimum_required(VERSION 3.20)

project(aoa_algorithm_utests LANGUAGES C CXX)

qorvo_initialize_post_project()

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

include(CTest)
include(GoogleTest)

find_package(googletest REQUIRED)
find_package(aoa_algorithm REQUIRED)

add_executable(aoa_algorithm_utests)

target_sources(aoa_algorithm_utests PRIVATE src/test_aoa_algorithm.cc)

target_link_libraries(aoa_algorithm_utests PRIVATE aoa_algorithm_impl gmock_main gtest gmock)

gtest_discover_tests(aoa_algorithm_utests EXTRA_ARGS "$ENV{TESTARGS}")

qorvo_apply_common_target_options(aoa_algorithm_utests)

# TODO Coverage
