# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

add_executable(cherry-get-calib-app get_calib_app.c get_calib_app_params.c)
target_link_libraries(cherry-get-calib-app PUBLIC qosal cherry_core cherry_uwbs_config utilities)

install(TARGETS cherry-get-calib-app RUNTIME)
