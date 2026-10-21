cmake_minimum_required(VERSION 3.13)
project(qmrom_examples)

set(ROOT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_subdirectory(${ROOT_DIR} qmrom)
add_subdirectory(${ROOT_DIR}/qm-utils/qmutils qmutils)

add_executable(qmrom_update_firmware qmrom_update_firmware.c)

target_link_libraries(qmrom_update_firmware PUBLIC qmrom qmutils_multichan)

install(TARGETS qmrom_update_firmware RUNTIME DESTINATION bin)

# Standard installation paths
include(GNUInstallDirs)
