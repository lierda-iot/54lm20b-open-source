# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

include_guard(GLOBAL)
include(${CMAKE_CURRENT_SOURCE_DIR}/../tools/cmake/helpers.cmake)

# Cherry implementation library
if(NOT CONFIG_Q_CHERRY_IMPL_NONE)
  if(CONFIG_Q_CHERRY_IMPL_GMOCK)
    add_subdirectory(gmock)
  else()
    add_subdirectory(core)
    add_subdirectory(ccc)
    add_subdirectory(config)
    add_subdirectory(fira)
    add_subdirectory(proxy)
    add_subdirectory(radar)
    qorvo_add_subdirectory(rtls)
  endif()
endif()
