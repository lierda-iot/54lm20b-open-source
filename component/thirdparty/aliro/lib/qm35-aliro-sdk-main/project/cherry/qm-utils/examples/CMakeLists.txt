cmake_minimum_required(VERSION 3.13)
project(qmutils_examples)

set(ROOT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)
list(APPEND CMAKE_MODULE_PATH ${ROOT_DIR}/tools/cmake)

include(qbuild)
add_compile_options(-Wpedantic)

set(CONFIG_QOSAL_IMPL_LINUX 1)
set(CONFIG_QLOG_LEVEL QLOG_LEVEL_DEBUG)

add_subdirectory(${ROOT_DIR}/deps/qosal qosal) # needed by qmutils
add_subdirectory(${ROOT_DIR}/qmutils qmutils)

add_executable(get_device_info get_device_info.c)
add_executable(get_coredump get_coredump.c)
add_executable(qm_example qm_example.c)
add_executable(qtrace_set_level qtrace_set_level.c)
add_executable(log_example log_example.c)

target_link_libraries(get_device_info PUBLIC qmutils_multichan)
target_link_libraries(get_coredump PUBLIC qmutils_multichan)
target_link_libraries(qm_example PUBLIC qmutils_multichan)
target_link_libraries(qtrace_set_level PUBLIC qmutils_multichan)
target_link_libraries(log_example PUBLIC qmutils_multichan)

install(TARGETS get_device_info RUNTIME DESTINATION bin)
install(TARGETS get_coredump RUNTIME DESTINATION bin)
install(TARGETS qm_example RUNTIME DESTINATION bin)
install(TARGETS qtrace_set_level RUNTIME DESTINATION bin)
install(TARGETS log_example RUNTIME DESTINATION bin)

# Standard installation paths
include(GNUInstallDirs)
