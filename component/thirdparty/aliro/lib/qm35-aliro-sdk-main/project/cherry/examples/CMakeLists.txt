# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

cmake_minimum_required(VERSION 3.13)

add_subdirectory(utilities)
qorvo_add_subdirectory(utilities_rtls)
add_subdirectory(qm35_fw_upload)
add_subdirectory(cherry)
add_subdirectory(uci_bridge)
qorvo_add_subdirectory(aliro_access_manager)
