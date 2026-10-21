include(Sanitize)
include(Coverage)
include(helpers)

set(QTEST_MODE_LIST SANITY COVERAGE NONE)

if(NOT QTEST_MODE)
  set(QTEST_MODE NONE)
endif()

#
# Check user arguments
#
if(NOT QTEST_MODE IN_LIST QTEST_MODE_LIST)
  message(FATAL_ERROR "Invalid QTEST_MODE, expecting: ${QTEST_MODE_LIST} but got ${QTEST_MODE}")
endif()

if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
  message(WARNING "Build Type must be set to debug when building unit tests")
  set(CMAKE_BUILD_TYPE Debug)
endif()

# Enable current test mode for target
function(target_activate_test_mode lib)
  if(${QTEST_MODE} STREQUAL "COVERAGE")
    target_coverage(${lib})
  elseif(${QTEST_MODE} STREQUAL "SANITY")
    target_sanitize(${lib})
  endif()
endfunction()

# Displays (notice) all configurations.
function(display_configs)
  set(impl_list NONE DEFAULT GMOCK)
  message(NOTICE "Components implementation:")
  foreach(component IN LISTS COMPONENT_LIST)
    if(${CONFIG_Q_${component}})
      message(NOTICE "- ${component} is active")
    endif()
    foreach(impl IN LISTS impl_list)
      if(${CONFIG_Q_${component}_IMPL_${impl}})
        message(NOTICE "- ${component} implementation is ${impl}")
      endif()
    endforeach()
  endforeach()
  message(NOTICE "")
endfunction()

# Declares default configuration for all test programs.
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Set default implementations. Declares CONFIG for all components libraries with GMOCK by default to
# not duplicated all these lines in all unit test programs.
set(COMPONENT_LIST
    QOSAL_V1
    QHAL
    QPLATFORM
    QBLK
    QMATH
    QUTILS
    QOBPACK
    QTRACE
    UWBMAC
    UWBMAC_COMMON
    UWBMAC_EMBEDDED
    UCI_CORE
    UCI_BACKEND
    UCI_BACKEND_COORDINATOR
    LINUX_COMPAT
    LLHW
    QUWBS
    QTRACE_MODULES
    CONFIG_MANAGER
    CONFIG_MANAGER_PLUGINS_L1_CONFIG
    CONFIG_MANAGER_PLUGINS_MAC_CONFIG
    MCPS
    HW_TESTER
    DEVICE_CORE
    QACTIVE
)
foreach(component IN LISTS COMPONENT_LIST)
  qorvo_enable_component(${component} GMOCK)
endforeach()
# These components don't provide a GMOCK implementation.
qorvo_enable_component(QOBPACK DEFAULT)
qorvo_enable_component(UWBMAC_EMBEDDED NONE)
qorvo_enable_component(UWBMAC_COMMON NONE)
qorvo_enable_component(QTRACE_MODULES NONE)
qorvo_enable_component(QACTIVE DEFAULT)

add_compile_options(-Wno-deprecated -Wno-deprecated-declarations)
