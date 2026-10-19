#
# Copyright (c) 2025 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#

set(UCI_HOST_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)

zephyr_include_directories(.)
zephyr_include_directories(plat)
zephyr_include_directories(${UCI_HOST_SRC_DIR}/host)
zephyr_include_directories(${UCI_HOST_SRC_DIR}/lib)
zephyr_include_directories(${UCI_HOST_SRC_DIR}/packets)
zephyr_include_directories(${UCI_HOST_SRC_DIR}/plat_template)
zephyr_include_directories(${UCI_HOST_SRC_DIR}/types)

# UWB Aliro interface implementation
zephyr_library_sources(
  uwb_impl.cpp
  aliro_proto.cpp
)

# Platform adaptation layer
zephyr_library_sources(
  plat/uh_port_impl.c
  plat/uh_port_uart.c
  plat/uh_worker.cpp
)

# UCI Host library - new structure
zephyr_library_sources(
  # Host layer
  ${UCI_HOST_SRC_DIR}/host/easy_intf.c
  ${UCI_HOST_SRC_DIR}/host/raw_intf.c
  ${UCI_HOST_SRC_DIR}/host/uh_bus.c
  ${UCI_HOST_SRC_DIR}/host/uh_internal.c
  ${UCI_HOST_SRC_DIR}/host/uh_plat.c
  ${UCI_HOST_SRC_DIR}/host/uh_sess.c
  ${UCI_HOST_SRC_DIR}/host/uh_uwbs.c

  # Packet handling
  ${UCI_HOST_SRC_DIR}/packets/depack_data_msg.c
  ${UCI_HOST_SRC_DIR}/packets/depack_ntf.c
  ${UCI_HOST_SRC_DIR}/packets/depack_resp.c
  ${UCI_HOST_SRC_DIR}/packets/pack_core.c
  ${UCI_HOST_SRC_DIR}/packets/pack_helper.c
  ${UCI_HOST_SRC_DIR}/packets/pack_sess_cfg.c
  ${UCI_HOST_SRC_DIR}/packets/pack_sess_ctrl.c
  ${UCI_HOST_SRC_DIR}/packets/pack_vend.c
  ${UCI_HOST_SRC_DIR}/packets/uci_depack.c

  # Utilities
  ${UCI_HOST_SRC_DIR}/lib/mk_list.c
)

# mk_list.c uses GNU variadic macro extension, suppress warning
set_source_files_properties(
  ${UCI_HOST_SRC_DIR}/lib/mk_list.c
  PROPERTIES COMPILE_FLAGS "-Wno-gnu-zero-variadic-macro-arguments"
)
