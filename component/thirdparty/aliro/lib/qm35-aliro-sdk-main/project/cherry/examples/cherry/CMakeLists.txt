# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

# Zephyr build.
if(CONFIG_CHERRY_EXAMPLES_ZEPHYR)
  zephyr_library_named(cherry_examples)
  zephyr_library_sources(
    twr_app/twr_app.c
    twr_app/twr_app_params.c
    device_app/device_app.c
    device_app/device_app_params.c
    dl_tdoa_app/dl_tdoa_app.c
    dl_tdoa_app/dl_tdoa_app_params.c
    get_calib_app/get_calib_app.c
    get_calib_app/get_calib_app_params.c
    multi_session_app/multi_session_app.c
    multi_session_app/multi_session_app_params.c
    radar_app/radar_app.c
    radar_app/radar_app_params.c
    360_2d_aoa_app/360_2d_aoa_app.c
    360_2d_aoa_app/360_2d_aoa_app_params.c
    disambiguation_demo/disambiguation_demo.c
    disambiguation_demo/disambiguation_demo_params.c
  )
  zephyr_include_directories(
    twr_app
    device_app
    dl_tdoa_app
    get_calib_app
    radar_app
    multi_session_app
    aliro_app
    360_2d_aoa_app
    disambiguation_demo
  )
  zephyr_library_link_libraries(
    qosal
    cherry_core
    cherry_fira
    cherry_radar
    aoa_algorithm_impl
    mti_algorithm_impl
    aliro_disambiguation
    PUBLIC
    m
  )

  # Linux user mode build.
else()
  option(CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT "Enable getopt support in Cherry sample apps" ON)
  if(CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT)
    add_definitions(-DCONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT)
  endif()

  if(CONFIG_CHERRY_CALIB_FOLDER)
    add_definitions(-DCONFIG_CHERRY_CALIB_FOLDER)
  endif()

  qorvo_add_subdirectory(aliro_app)
  add_subdirectory(device_app)
  add_subdirectory(dl_tdoa_app)
  add_subdirectory(get_calib_app)
  add_subdirectory(multi_session_app)
  add_subdirectory(360_2d_aoa_app)
  add_subdirectory(radar_app)
  qorvo_add_subdirectory(rtls_app)
  add_subdirectory(twr_app)
endif()
