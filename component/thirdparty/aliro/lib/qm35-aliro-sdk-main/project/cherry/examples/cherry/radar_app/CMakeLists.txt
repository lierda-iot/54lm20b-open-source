# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

add_executable(cherry-radar-app radar_app.c radar_app_params.c)
target_link_libraries(
  cherry-radar-app PUBLIC qosal cherry_core cherry_uwbs_config cherry_radar utilities
)
if(CONFIG_Q_MTI_ALGORITHM)
  target_link_libraries(cherry-radar-app PUBLIC mti_algorithm_impl)
  add_definitions(-DCONFIG_Q_MTI_ALGORITHM)
endif()

install(TARGETS cherry-radar-app RUNTIME)
