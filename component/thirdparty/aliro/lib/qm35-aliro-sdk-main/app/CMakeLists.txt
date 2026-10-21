# SPDX-FileCopyrightText: Copyright (c) 2024 Qorvo, Inc.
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

list(
  APPEND
  ZEPHYR_EXTRA_MODULES
  ${PROJECT_SOURCE_DIR}/cherry/aliro-disambiguation
  ${PROJECT_SOURCE_DIR}/cherry/aoa-algorithm
  ${PROJECT_SOURCE_DIR}/cherry/pp-algorithm
  ${PROJECT_SOURCE_DIR}/cherry/qosal
  ${PROJECT_SOURCE_DIR}/cherry/qm-utils
  ${PROJECT_SOURCE_DIR}/cherry/uci
  ${PROJECT_SOURCE_DIR}/cherry/cherry
  ${PROJECT_SOURCE_DIR}/cherry/examples/utilities
  ${PROJECT_SOURCE_DIR}/cherry/examples/cherry
  ${PROJECT_SOURCE_DIR}/cherry/examples/uci_bridge)

# ZEPHYR_EXTRA_MODULES must be defined before find_package(Zephyr...). But
# before find_package(Zephyr...), CONFIG_* from prj.conf are not defined. So,
# conditionnal ZEPHYR_EXTRA_MODULES can't rely on CONFIG_* and must rely on
# directory presence.

if(EXISTS ${PROJECT_SOURCE_DIR}/modules/hal/qorvo)
  list(APPEND ZEPHYR_EXTRA_MODULES ${PROJECT_SOURCE_DIR}/modules/hal/qorvo)
endif()

if(EXISTS ${PROJECT_SOURCE_DIR}/cherry/cherry/rtls
   AND EXISTS ${PROJECT_SOURCE_DIR}/cherry/examples/cherry/rtls_app)
  list(APPEND ZEPHYR_EXTRA_MODULES
       ${PROJECT_SOURCE_DIR}/cherry/examples/cherry/rtls_app
       ${PROJECT_SOURCE_DIR}/cherry/examples/utilities_rtls)
  list(APPEND EXTRA_CONF_FILE rtls_examples.conf)
endif()

if(EXISTS ${PROJECT_SOURCE_DIR}/cherry/aliro_uwb_adapter
   AND EXISTS ${PROJECT_SOURCE_DIR}/cherry/examples/aliro_access_manager)
  list(APPEND ZEPHYR_EXTRA_MODULES
       ${PROJECT_SOURCE_DIR}/cherry/aliro_uwb_adapter
       ${PROJECT_SOURCE_DIR}/cherry/examples/aliro_access_manager)
  list(APPEND EXTRA_CONF_FILE aliro_uwb_adapter.conf)
endif()

if(EXISTS ${PROJECT_SOURCE_DIR}/cherry/examples/cherry/aliro_app)
  list(APPEND ZEPHYR_EXTRA_MODULES
       ${PROJECT_SOURCE_DIR}/cherry/examples/cherry/aliro_app)
  list(APPEND EXTRA_CONF_FILE aliro_examples.conf)
endif()

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

zephyr_library_link_libraries(qosal cherry_core cherry_fira cherry_radar
                              aoa_algorithm)
zephyr_library_link_libraries_ifdef(CONFIG_Q_RTLS_EXAMPLES_IMPL_ZEPHYR
                                    cherry_rtls)
zephyr_library_link_libraries_ifdef(CONFIG_Q_ALIRO_UWB_ADAPTER
                                    aliro_uwb_adapter)
zephyr_library_link_libraries_ifdef(CONFIG_Q_ALIRO_DISAMBIGUATION
                                    aliro_disambiguation)
zephyr_library_link_libraries_ifdef(CONFIG_Q_ALIRO_EXAMPLES_IMPL_ZEPHYR
                                    cherry_ccc)
zephyr_library_link_libraries_ifdef(CONFIG_Q_MTI_ALGORITHM_IMPL_ZEPHYR
                                    mti_algorithm)

project(app LANGUAGES C)

target_sources(
  app
  PRIVATE src/main.c
          src/main_qtrace.c
          src/rtt.c
          src/coredump.c
          src/qsoc_flash_bridge.c
          src/shell_utils.c
          src/uci_bridge.c)

target_sources_ifdef(CONFIG_USBD_ENABLE app PRIVATE src/usbd_cfg.c)

zephyr_library_compile_definitions_ifdef(CONFIG_QM_FIRMWARE_EMBEDDED
                                         HAVE_HSSPI_SPI)
if(CONFIG_QM_FIRMWARE_EMBEDDED)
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
endif()
target_sources_ifdef(CONFIG_QM_FIRMWARE_EMBEDDED app PRIVATE
                     src/main_fwupdate.c src/qm_firmware.c)
