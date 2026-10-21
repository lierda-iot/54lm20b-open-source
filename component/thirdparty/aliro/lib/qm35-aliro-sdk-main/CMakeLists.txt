# SPDX-FileCopyrightText: Copyright (c) 2021 Nordic Semiconductor ASA
# SPDX-FileCopyrightText: Copyright (c) 2024 Qorvo, Inc.
# SPDX-License-Identifier: Apache-2.0
#
# This CMake file is picked by the Zephyr build system because it is defined as
# the module CMake entry point (see zephyr/module.yml).

zephyr_include_directories(include)

add_subdirectory_ifdef(CONFIG_QM35_UWB_ZEPHYR drivers)
add_subdirectory_ifdef(CONFIG_QM35_UWB_ZEPHYR project/cherry/cherry)
add_subdirectory_ifdef(CONFIG_QM35_UWB_ZEPHYR project/cherry/qosal)
add_subdirectory_ifdef(CONFIG_QM35_UWB_ZEPHYR project/cherry/uci)
add_subdirectory_ifdef(CONFIG_QM35_UWB_ZEPHYR project/cherry/qm-utils/qmutils)
add_subdirectory_ifdef(CONFIG_QM35_UWB_ZEPHYR
                       project/cherry/aliro-disambiguation)

add_subdirectory_ifdef(CONFIG_QM35_UWB_ALIRO_ZEPHYR
                       project/cherry/aliro_uwb_adapter)

add_subdirectory_ifdef(CONFIG_CHERRY_EXAMPLES_ZEPHYR drivers)
add_subdirectory_ifdef(CONFIG_LIBQMROM_ZEPHYR project/libqmrom)
