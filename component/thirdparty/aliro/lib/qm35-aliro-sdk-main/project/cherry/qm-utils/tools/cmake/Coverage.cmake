find_program(LCOV lcov REQUIRED)
find_program(GENHTML genhtml REQUIRED)

# find configuration file path
find_path(COVERAGE_DIR "lcovrc" HINTS ${CMAKE_CURRENT_LIST_DIR})
if(${COVERAGE_DIR} MATCHES COVERAGE_DIR-NOTFOUND)
  message(FATAL_ERROR "Couldn't locate lcov configuration file")
endif()

# Add coverage build flags to a target.
function(target_coverage target)
  target_compile_options(${target} PRIVATE --coverage)
  target_link_options(${target} PUBLIC --coverage)
endfunction()

# Add a coverage target.
function(add_coverage)
  set(oneValueArgs NAME)
  set(multiValueArgs INCLUDE EXCLUDE)
  cmake_parse_arguments(PARSE_ARGV 0 ARG "${options}" "${oneValueArgs}" "${multiValueArgs}")
  #
  # Parse arguments.
  #
  if(NOT DEFINED ARG_NAME)
    message(FATAL_ERROR "no NAME given")
  endif()
  if(NOT DEFINED ARG_EXCLUDE)
    # Keep only the targeted code in coverage.
    list(APPEND lcov_exclude_dir "${CMAKE_CURRENT_SOURCE_DIR}/*")
  else()
    foreach(elt IN LISTS ARG_EXCLUDE)
      list(APPEND lcov_exclude_dir "${elt}")
    endforeach()
  endif()
  if(NOT DEFINED ARG_INCLUDE)
    # Removes utest source file from the coverage.
    list(APPEND lcov_include_dir "${CMAKE_CURRENT_SOURCE_DIR}/../*")
  else()
    foreach(elt IN LISTS ARG_INCLUDE)
      list(APPEND lcov_include_dir "${elt}")
    endforeach()
  endif()

  #
  # Uses arguments parsed.
  #
  list(APPEND gtest_flags --gtest_brief=1)
  list(APPEND gtest_flags --gtest_output=xml:${ARG_NAME}_report.xml)
  separate_arguments(elt NATIVE_COMMAND $ENV{TESTFLAGS})
  list(APPEND gtest_flags ${elt})
  foreach(elt IN LISTS lcov_include_dir)
    cmake_path(ABSOLUTE_PATH elt NORMALIZE)
    list(APPEND lcov_flags --include ${elt})
  endforeach()
  foreach(elt IN LISTS lcov_exclude_dir)
    cmake_path(ABSOLUTE_PATH elt NORMALIZE)
    list(APPEND lcov_flags --exclude ${elt})
  endforeach()
  set(configfile --config-file ${COVERAGE_DIR}/lcovrc)
  list(APPEND lcov_flags ${configfile})

  #
  # Builds commands.
  #
  add_custom_command(
    OUTPUT ${ARG_NAME}.info
    COMMAND ${LCOV} -q --directory . --zerocounters
    COMMAND ${LCOV} ${lcov_flags} -q --directory . --capture --initial --output-file
            ${ARG_NAME}_base.info
    COMMAND ${ARG_NAME} ${gtest_flags}
    COMMAND ${LCOV} ${lcov_flags} -q --directory . --capture --output-file ${ARG_NAME}_test.info
    COMMAND ${LCOV} ${lcov_flags} --add-tracefile ${ARG_NAME}_base.info --add-tracefile
            ${ARG_NAME}_test.info --output-file ${ARG_NAME}.info
    BYPRODUCTS ${ARG_NAME}_base.info ${ARG_NAME}_test.info ${ARG_NAME}_report.xml
    DEPENDS ${ARG_NAME}
    WORKING_DIRECTORY ${PROJECT_BINARY_DIR}
    VERBATIM
    COMMENT "Generating LCOV info file"
  )
  add_custom_command(
    OUTPUT ${ARG_NAME}_coverage_html.stamp
    COMMAND ${GENHTML} ${configfile} -q --output-directory ${ARG_NAME}_coverage_html
            ${ARG_NAME}.info
    COMMAND touch ${ARG_NAME}_coverage_html.stamp
    BYPRODUCTS ${ARG_NAME}_coverage_html
    DEPENDS ${ARG_NAME}.info
    WORKING_DIRECTORY ${PROJECT_BINARY_DIR}
    VERBATIM
    COMMENT "Generating HTML coverage output"
  )
  add_custom_target(
    ${ARG_NAME}_coverage
    DEPENDS ${ARG_NAME}_coverage_html.stamp
    COMMENT "Dummy target to generate the coverage report"
  )
endfunction()
