# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

# Zephyr build.
if(CONFIG_CHERRY_EXAMPLES_ZEPHYR)
  zephyr_library_named(aliro_examples)
  zephyr_library_sources(aliro_app.c aliro_app_params.c)
  zephyr_include_directories(.)
  zephyr_library_link_libraries(qosal cherry_core cherry_ccc cherry_examples_utilities)

  # Linux user mode build.
else()
  add_executable(cherry-aliro-app aliro_app.c aliro_app_params.c)
  target_link_libraries(
    cherry-aliro-app PUBLIC qosal cherry_core cherry_uwbs_config cherry_ccc utilities
  )

  install(TARGETS cherry-aliro-app RUNTIME)
endif()
