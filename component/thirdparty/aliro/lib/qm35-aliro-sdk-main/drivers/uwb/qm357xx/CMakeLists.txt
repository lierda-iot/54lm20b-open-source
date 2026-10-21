# SPDX-FileCopyrightText: Copyright (c) 2024 Qorvo, Inc.
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

zephyr_library_named(hsspi)

zephyr_library_sources_ifdef(
  CONFIG_HSSPI bypass.c hsspi.c hsspi_helpers.c
  $<$<BOOL:${CONFIG_SHELL}>:shell.c>
  $<$<BOOL:${CONFIG_LIBQMROM_ZEPHYR}>:qmrom_wrappers.c>)

zephyr_library_link_libraries(qosal)
