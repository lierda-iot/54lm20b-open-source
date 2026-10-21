cmake_minimum_required(VERSION 3.21)

option(HAVE_QM357XX "Enable support for QM357xx" ON)
option(HAVE_QM358XX "Enable support for QM358xx" ON)

option(HAVE_HSSPI_SPI "Enable support for HSSPI SPI" ON)

set(SOURCES
    src/qmrom.c
    $<$<BOOL:${HAVE_QM357XX}>:src/qmrom_qm357xx_c0.c>
    $<$<BOOL:${HAVE_QM358XX}>:src/qmrom_qm358xx_a0.c>
    src/qmrom_hsspi.c
    $<$<BOOL:${HAVE_HSSPI_SPI}>:src/qmrom_hsspi_spi.c
    src/qmrom_spi.c>
    src/qmrom_log.c
    src/qmrom_utils.c
)

if(CONFIG_LIBQMROM_ZEPHYR)
  # Zephyr build.

  zephyr_library_named(libqmrom)
  zephyr_library_sources(${SOURCES})
  zephyr_library_compile_definitions(
    $<$<BOOL:${HAVE_QM357XX}>:HAVE_QM357XX> $<$<BOOL:${HAVE_QM358XX}>:HAVE_QM358XX>
    $<$<BOOL:${HAVE_HSSPI_SPI}>:HAVE_HSSPI_SPI> $<$<BOOL:${HAVE_HSSPI_UCI}>:HAVE_HSSPI_UCI>
  )
  zephyr_include_directories(include)

elseif(NOT ZEPHYR_BASE)
  # Non Zephyr builds. This elseif() is necessary to avoid the Zephyr build failing if
  # CONFIG_LIBQMROM_ZEPHYR is not enabled.

  project(qmrom)

  if(${CMAKE_SYSTEM_NAME} STREQUAL Linux OR ${CMAKE_SYSTEM_NAME} STREQUAL Android)
    option(HAVE_HSSPI_UCI "Enable support for HSSPI UCI" ON)
  endif()

  set(CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/tools/cmake)
  include(qbuild)

  add_library(qmrom ${SOURCES})

  if(HAVE_HSSPI_UCI)
    if(PROJECT_IS_TOP_LEVEL)
      set(CONFIG_QOSAL_IMPL_LINUX 1)
      set(CONFIG_QLOG_LEVEL QLOG_LEVEL_DEBUG)
      add_subdirectory(deps/qosal) # Needed by qmutils
      add_subdirectory(deps/qm-utils/qmutils)
    endif()
    target_link_libraries(qmrom PRIVATE qmutils_multichan)
    target_sources(qmrom PRIVATE src/qmrom_hsspi_uci.c)
  endif()

  target_sources(qmrom PRIVATE ${SOURCES})
  target_compile_definitions(
    qmrom
    PUBLIC $<$<BOOL:${HAVE_QM357XX}>:HAVE_QM357XX> $<$<BOOL:${HAVE_QM358XX}>:HAVE_QM358XX>
           $<$<BOOL:${HAVE_HSSPI_SPI}>:HAVE_HSSPI_SPI> $<$<BOOL:${HAVE_HSSPI_UCI}>:HAVE_HSSPI_UCI>
  )
  target_include_directories(qmrom PUBLIC include)

endif()
