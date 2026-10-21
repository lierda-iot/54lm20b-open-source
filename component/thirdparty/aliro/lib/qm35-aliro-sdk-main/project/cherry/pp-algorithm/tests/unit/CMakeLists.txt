# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.20)

project(cir_pp_algorithm_utests LANGUAGES C CXX)

qorvo_initialize_post_project()

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

include(CTest)
include(GoogleTest)

find_package(googletest REQUIRED)
find_package(cir_pp_algorithm REQUIRED)

add_executable(cir_pp_algorithm_utests)

target_sources(cir_pp_algorithm_utests PRIVATE src/test_cir_pp_algorithm.cc)

target_link_libraries(cir_pp_algorithm_utests PRIVATE cir_pp_algorithm_impl gmock_main gtest gmock)

gtest_discover_tests(cir_pp_algorithm_utests EXTRA_ARGS "$ENV{TESTARGS}")

qorvo_apply_common_target_options(cir_pp_algorithm_utests)

# TODO Coverage
