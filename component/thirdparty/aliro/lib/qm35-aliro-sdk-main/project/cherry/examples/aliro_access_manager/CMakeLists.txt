# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

set(ACCESS_MANAGER_SOURCES aliro_access_manager_app.c aliro_access_manager_app_params.c
                           ble_messages.c
)

# Zephyr build.
if(CONFIG_CHERRY_EXAMPLES_ZEPHYR)
  zephyr_library_named(aliro_access_manager)
  zephyr_library_sources(${ACCESS_MANAGER_SOURCES})
  zephyr_include_directories(.)
  zephyr_library_link_libraries(qosal cherry_core cherry_examples_utilities aliro_uwb_adapter)

  # Linux user mode build.
else()
  option(CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT "Enable getopt support in Cherry sample apps" ON)
  if(CONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT)
    add_definitions(-DCONFIG_CHERRY_EXAMPLES_GETOPT_SUPPORT)
  endif()

  if(CONFIG_CHERRY_CALIB_FOLDER)
    add_definitions(-DCONFIG_CHERRY_CALIB_FOLDER)
  endif()

  add_executable(aliro-access-manager-app ${ACCESS_MANAGER_SOURCES})
  target_link_libraries(
    aliro-access-manager-app PUBLIC qosal cherry_core cherry_uwbs_config utilities
                                    aliro_uwb_adapter
  )
  install(TARGETS aliro-access-manager-app RUNTIME)
endif()
