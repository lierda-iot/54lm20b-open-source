# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

project(cherry)

include(CMakeDependentOption)

set(CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/tools/cmake)

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

find_package(PkgConfig REQUIRED)

option(BUILD_SHARED_LIBS "Build using shared libraries" OFF)
option(CONFIG_Q_ALIRO_UWB_ADAPTER "Enable Aliro UWB Adapter library" ON)
option(CONFIG_Q_ALIRO_UWB_ADAPTER_IMPL_DEFAULT "Enable Aliro UWB Adapter default implementation" ON)
option(CONFIG_Q_AOA_ALGORITHM "Enable AOA algorithm library" ON)
option(CONFIG_Q_AOA_ALGORITHM_IMPL_DEFAULT "Enable AOA algorithm default implementation" ON)
set(_CONFIG_Q_VENDOR_EXT_DISABLED
    OFF
    CACHE INTERNAL "Disable vendor extensions"
)
option(CONFIG_Q_MTI_ALGORITHM "Enable MTI algorithm library" ON)
option(CONFIG_Q_MTI_ALGORITHM_IMPL_DEFAULT "Enable MTI algorithm default implementation" ON)
option(CONFIG_Q_ALIRO_DISAMBIGUATION "Enable Aliro Disambiguation Algorithm" ON)

set(CONFIG_QOSAL_IMPL_LINUX 1)
set(CONFIG_QLOG_LEVEL QLOG_LEVEL_DEBUG) # QLOG_LEVEL_DEBUG = 4
set(CONFIG_QLOG_OUTPUT cherry_log_output)

option(CONFIG_UWBS_CONFIGURATION "Enable UWBS configuration APIs, requires file system support" ON)
cmake_dependent_option(
  CONFIG_CHERRY_CALIB_FOLDER "Enable cherry calibration folder APIs, requires file system support"
  ON "CONFIG_UWBS_CONFIGURATION" OFF
)

if(CONFIG_CHERRY_CALIB_FOLDER AND NOT CONFIG_UWBS_CONFIGURATION)
  message(
    FATAL_ERROR "CONFIG_CHERRY_CALIB_FOLDER can not be enabled without CONFIG_UWBS_CONFIGURATION"
  )
endif()

option(CHERRY_PEDANTIC_BUILD "Enaable pedantic build" OFF)

if(CHERRY_PEDANTIC_BUILD)
  add_compile_options(-Wpedantic)
endif()

include(qbuild)

# Must add qosal before aoa-algorithm for proper dependency resolution
add_subdirectory(qosal)
# Must stay before uci subdirectory.
add_subdirectory(qm-utils/qmutils)
add_subdirectory(uci)

# Add AOA algorithm library (depends on qosal, so qosal must be added first)
add_subdirectory(aoa-algorithm)
add_subdirectory(pp-algorithm)

if(CONFIG_UWBS_CONFIGURATION)
  pkg_check_modules(LIBYAML yaml-0.1)
  if(NOT LIBYAML_FOUND)
    message(FATAL_ERROR "libyaml not found!")
  endif()
endif()

option(CHERRY_GTESTS "Enable build of Cherry test suites for target" OFF)
if(IS_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/cherry)
  add_subdirectory(cherry)
  if(CONFIG_UWBS_CONFIGURATION)
    add_subdirectory(uwbs_config)
  endif()
  if(CHERRY_GTESTS)
    add_subdirectory(cherry/utest)
  endif()
endif()

option(UCI_GTESTS "Enable build of UCI test suites for target" OFF)
if(UCI_GTESTS)
  add_subdirectory(uci/utest)
endif()

add_subdirectory(examples)
qorvo_add_subdirectory(cherry/ftest)

qorvo_add_subdirectory(aliro_uwb_adapter)
qorvo_add_subdirectory(aliro-disambiguation)
