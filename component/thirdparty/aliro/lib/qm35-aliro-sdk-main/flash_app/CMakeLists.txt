# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13.1)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../project/cherry)
  # If the cherry project directory exists, use it as the source directory
  set(PROJECT_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../project)
else()
  # Otherwise, use the current source directory
  set(PROJECT_SOURCE_DIR $ENV{ZEPHYR_BASE}/..)
  set(CHERRY_RELATIVE_PATH "../")
endif()

# Set environment variable for Kconfig to use the correct path
set(ENV{CHERRY_PROJECT_PATH} ${CHERRY_RELATIVE_PATH})

message("Cherry directory: PROJECT_SOURCE_DIR=${PROJECT_SOURCE_DIR}")
message("Cherry directory: CHERRY_RELATIVE_PATH=${CHERRY_RELATIVE_PATH}")

include(${PROJECT_SOURCE_DIR}/cherry/tools/cmake/helpers.cmake)

list(APPEND ZEPHYR_EXTRA_MODULES ${PROJECT_SOURCE_DIR}/cherry/qosal
     ${PROJECT_SOURCE_DIR}/cherry/qm-utils ${PROJECT_SOURCE_DIR}/cherry/uci
     ${PROJECT_SOURCE_DIR}/cherry/cherry)

# ZEPHYR_EXTRA_MODULES must be defined before find_package(Zephyr...). But
# before find_package(Zephyr...), CONFIG_* from prj.conf are not defined. So,
# conditionnal ZEPHYR_EXTRA_MODULES can't rely on CONFIG_* and must rely on
# directory presence.

if(EXISTS ${PROJECT_SOURCE_DIR}/modules/hal/qorvo)
  list(APPEND ZEPHYR_EXTRA_MODULES ${PROJECT_SOURCE_DIR}/modules/hal/qorvo)
endif()

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

zephyr_library_link_libraries(qosal cherry_core)

zephyr_library_compile_definitions(HAVE_HSSPI_SPI)

project(app LANGUAGES C)

if(CONFIG_QM_FIRMWARE_PATH STREQUAL "")
  message(WARNING "CONFIG_QM_FIRMWARE_PATH is not set, using dummy firmware.")
else()
  add_custom_command(
    OUTPUT src/qm_firmware.c
    COMMAND
      ${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_fw_array.sh
      ${CMAKE_CURRENT_SOURCE_DIR}/../${CONFIG_QM_FIRMWARE_PATH}
      src/qm_firmware.c
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../${CONFIG_QM_FIRMWARE_PATH}
    COMMENT "Generating firmware array from
       ${CMAKE_CURRENT_SOURCE_DIR}/..${CONFIG_QM_FIRMWARE_PATH}")
endif()

target_sources(app PRIVATE src/main.c src/qm_firmware.c)
