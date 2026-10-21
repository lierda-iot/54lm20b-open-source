include(Sanitize)
include(Coverage)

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

# Enable current test mode for target
function(target_activate_test_mode lib)
  if(${QTEST_MODE} STREQUAL "COVERAGE")
    target_coverage(${lib})
  elseif(${QTEST_MODE} STREQUAL "SANITY")
    target_sanitize(${lib})
  endif()
endfunction()
