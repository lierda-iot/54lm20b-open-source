# SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
#
# SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3

set(FLAG_FOR_qram_report ram)
set(FLAG_FOR_qrom_report rom)
set(FLAG_FOR_qfootprint all -q)
set(REPORT_DEPTH 99)

foreach(report qram_report qrom_report qfootprint)
  add_custom_target(
    ${report}
    ${PYTHON_EXECUTABLE}
    ${ZEPHYR_BASE}/scripts/footprint/size_report
    -k
    ${ZEPHYR_BINARY_DIR}/${KERNEL_ELF_NAME}
    -z
    ${CMAKE_CURRENT_LIST_DIR}/../../
    -o
    ${CMAKE_BINARY_DIR}
    --workspace=${ROOT_DIR}
    -d
    ${REPORT_DEPTH}
    -q
    --json
    ${report}.json
    ${FLAG_FOR_${report}}
    DEPENDS ${logical_target_for_zephyr_elf}
            $<TARGET_PROPERTY:zephyr_property_target,${report}_DEPENDENCIES>
    USES_TERMINAL
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Execute size_report script"
  )
endforeach()

add_custom_target(
  qpuncover
  ${PYTHON_EXECUTABLE}
  ${CMAKE_CURRENT_LIST_DIR}/../../deps/puncover/runner.py
  --elf_file
  ${ZEPHYR_BINARY_DIR}/${KERNEL_ELF_NAME}
  --gcc_tools_base
  ${CROSS_COMPILE}
  --src_root
  ${CMAKE_CURRENT_LIST_DIR}/../../
  --build_dir
  ${CMAKE_BINARY_DIR}
  --json
  puncover.json
  DEPENDS ${logical_target_for_zephyr_elf}
          $<TARGET_PROPERTY:zephyr_property_target,${report}_DEPENDENCIES>
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
  USES_TERMINAL
  COMMENT "Execute qpuncover script"
)

find_program(PAHOLE pahole)

if(NOT ${PAHOLE} STREQUAL PAHOLE-NOTFOUND)
  add_custom_target(
    qpahole
    ${PAHOLE}
    --anon_include
    --nested_anon_include
    --show_decl_info
    $<$<BOOL:${CMAKE_VERBOSE_MAKEFILE}>:--verbose>
    ${ZEPHYR_BINARY_DIR}/${KERNEL_ELF_NAME}
    ">pahole.txt"
    DEPENDS ${logical_target_for_zephyr_elf}
            $<TARGET_PROPERTY:zephyr_property_target,${report}_DEPENDENCIES>
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    USES_TERMINAL
    COMMENT "Execute qpahole binary"
  )
endif()

add_custom_target(
  qmemreport
  ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/../qmemreport/qmemreport.py --rom=qrom_report.json
  --ram=qram_report.json --puncover=puncover.json "$<$<TARGET_EXISTS:qpahole>:--pahole=pahole.txt>"
  DEPENDS qrom_report qram_report qpuncover $<TARGET_NAME_IF_EXISTS:qpahole>
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
  USES_TERMINAL
  COMMENT "Execute qmemreport script"
)
