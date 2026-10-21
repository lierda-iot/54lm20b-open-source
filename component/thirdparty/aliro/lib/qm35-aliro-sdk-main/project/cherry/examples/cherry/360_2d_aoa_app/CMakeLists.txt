# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

add_executable(cherry-360-2d-aoa-app 360_2d_aoa_app.c 360_2d_aoa_app_params.c)
target_link_libraries(
  cherry-360-2d-aoa-app PUBLIC qosal cherry_core cherry_uwbs_config cherry_fira utilities
                               aoa_algorithm_impl
)

install(TARGETS cherry-360-2d-aoa-app RUNTIME)
