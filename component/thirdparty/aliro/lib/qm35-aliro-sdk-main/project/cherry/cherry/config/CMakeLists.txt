# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

include_guard(GLOBAL)

add_library(cherry_uwbs_config INTERFACE)
target_include_directories(cherry_uwbs_config INTERFACE include)

if(CONFIG_CHERRY_CALIB_FOLDER)

  add_library(cherry_uwbs_config_impl)

  target_include_directories(
    cherry_uwbs_config_impl
    PRIVATE ../core/src/
    PUBLIC include ../core/include
  )

  target_sources(cherry_uwbs_config_impl PRIVATE src/cherry_calib_folder.c)

  target_link_libraries(cherry_uwbs_config INTERFACE qosal cherry_uwbs_config_impl)

  target_link_libraries(
    cherry_uwbs_config_impl
    PUBLIC qosal
    PRIVATE uwbs_config
  )

  if(BUILD_SHARED_LIBS)
    install(TARGETS cherry_uwbs_config_impl LIBRARY)
  endif()

endif()
