#
# Copyright (c) 2025 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

zephyr_include_directories(.)

zephyr_library_sources(uwb.cpp)

if(CONFIG_UWB_MODULE_QM35)
  add_subdirectory(qm35_impl)
elseif(CONFIG_UWB_MODULE_MK8000)
  add_subdirectory(mk8000_impl)
else()
  add_subdirectory(custom_impl)
endif()
