#
# Copyright (c) 2023 Qorvo US, Inc.  All rights reserved.
#
# This software is proprietary to Qorvo; you may not use it for any purpose without first obtaining
# a license from Qorvo.
#
# Please contact Qorvo to inquire about licensing terms.
#

# This macro check defconfig installation and set Python_EXECUTABLE for the caller.
macro(_check_defconfig_package_installed)
  find_package(Python 3.8 QUIET REQUIRED COMPONENTS Interpreter)
  message(CHECK_START "Checking kconfiglib module is installed")
  execute_process(
    COMMAND ${Python_EXECUTABLE} -c "import defconfig, olddefconfig"
    ERROR_VARIABLE MODULE_CHECK_ERROR
  )
  if(MODULE_CHECK_ERROR)
    message(CHECK_FAIL "not found")
    message(
      FATAL_ERROR
        "defconfig module has not been found in your system."
        "Install it through your package manager (apt), you can use the following commands: "
        "apt install python3-kconfiglib"
    )
  endif()
  message(CHECK_PASS "found")
endmacro()

# This macro update to PARENT_SCOPE all variables linked to config file.
macro(_generate_cmake_vars_from_config_file config_file)
  if(NOT EXISTS ${config_file})
    message(FATAL_ERROR "Unable to read '${config_file}'")
  endif()

  file(STRINGS ${config_file} file_contents REGEX "^.+$")
  message(DEBUG "Configuration variables are:")
  foreach(line IN LISTS file_contents)
    message(DEBUG "  '${line}'")
    if(line MATCHES "^([A-Za-z0-9_]*)=y$")
      set(${CMAKE_MATCH_1}
          ON
          PARENT_SCOPE
      )
    elseif(line MATCHES "^([A-Za-z0-9_]*)=n$")
      set(${CMAKE_MATCH_1}
          OFF
          PARENT_SCOPE
      )
    elseif(line MATCHES "^([A-Za-z0-9_]*)=([0-9]+)$")
      set(${CMAKE_MATCH_1}
          ${CMAKE_MATCH_2}
          PARENT_SCOPE
      )
    elseif(line MATCHES "^# ([A-Za-z0-9_]*) is not set$")
      unset(${CMAKE_MATCH_1} PARENT_SCOPE)
    else()
      message(FATAL_ERROR "Invalid line format: ${line}")
    endif()
  endforeach()
endmacro()

# This append existing cmake library to zephyr.
function(qorvo_append_cmake_library_to_zephyr lib)
  zephyr_append_cmake_library(${lib})
  # As Zephyr macros don't add INCLUDE_DIRECTORIES from these library, we need to manually add them.
  zephyr_include_directories($<TARGET_PROPERTY:${lib},INTERFACE_INCLUDE_DIRECTORIES>)
  zephyr_compile_definitions($<TARGET_PROPERTY:${lib},INTERFACE_COMPILE_DEFINITIONS>)
  target_link_libraries(${lib} PRIVATE $<BUILD_INTERFACE:zephyr_interface>)
endfunction()

# This function returns the current git tag or hash of the current caller directory in the variable
# GIT_TAG
function(qorvo_get_tag_hash complete_version)
  if(complete_version)
    execute_process(
      COMMAND git describe --exact-match --tags --dirty --match "R*"
      WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
      OUTPUT_VARIABLE git_tag
      ERROR_QUIET
    )

    if(NOT git_tag)
      execute_process(
        COMMAND git describe --tags --dirty --match "R*" --abbrev=12
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        OUTPUT_VARIABLE git_tag_hash
        ERROR_QUIET
      )

      if(NOT git_tag_hash)
        execute_process(
          COMMAND git log -1 --format=%H
          WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
          OUTPUT_VARIABLE git_hash
          OUTPUT_STRIP_TRAILING_WHITESPACE
        )
        set(git_tag_hash ${git_hash})
      else()
        # Add leading zeroes to the number of commits between the last tag and the HEAD
        string(REGEX MATCH "-[0-9]+-g" git_nb_commits ${git_tag_hash})
        string(REGEX MATCH "[0-9]+" git_nb_commits ${git_nb_commits})
        string(REGEX REPLACE "^.*(.....)\$" "\\1" git_nb_commits "00000${git_nb_commits}")

        # Replace -<nb commits tag/head>-g with fixed length element
        string(REGEX REPLACE "-[0-9]+-g" "-${git_nb_commits}-g" git_tag_hash ${git_tag_hash})
      endif()

      set(git_tag ${git_tag_hash})
    endif()
  else()
    execute_process(
      COMMAND git describe --dirty --always --match "R*"
      WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
      OUTPUT_VARIABLE git_tag
      OUTPUT_STRIP_TRAILING_WHITESPACE
    )
  endif()

  string(STRIP "${git_tag}" git_tag)
  set(GIT_TAG
      ${git_tag}
      PARENT_SCOPE
  )
endfunction()

# qorvo_install_target - helper to install the specific target in predefined directory.
#
# Automatically export the target archive, headers and provide a cmake file to import it. Only run
# if QORVO_EXPORT_LIBRARY is set.
#
# Parameters: target: cmake target to export.
#
function(qorvo_install_target target)
  if(NOT QORVO_EXPORT_LIBRARY)
    return()
  endif()
  cmake_minimum_required(VERSION 3.23)
  get_target_property(${target}_INCLUDES ${target} INTERFACE_INCLUDE_DIRECTORIES)
  get_target_property(${target}_SOURCE_DIR ${target} SOURCE_DIR)

  if(NOT ${target}_INCLUDES STREQUAL "${target}_INCLUDES-NOTFOUND")
    # Reset target interface to rewrite it with correct BUILD and INSTALL interface
    set_target_properties(${target} PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "")
    # filter to remove relative path as it is not possible to include them it should be removed once
    # the build system is cleaned
    foreach(dir ${${target}_INCLUDES})
      # Re-build the build interface identically, it will not impact the build
      target_include_directories(${target} INTERFACE $<BUILD_INTERFACE:${dir}>)

      # Ignore directories outside the current directory
      if(NOT dir MATCHES "/\\.\\." OR dir MATCHES "\\.\\./include")
        # Convert absolute path to relative
        string(REPLACE "${${target}_SOURCE_DIR}/" "" dir "${dir}")

        if(dir MATCHES "^include$")
          # Take into account all files and directories under include. The folder "include" cannot
          # be used directly in target_sources as it is also the base directory
          file(
            GLOB_RECURSE subdirectories_and_files
            RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}
            ${dir}/*.h ${dir}/*.hh ${dir}/*.hpp
          )
          set(base_directory ${CMAKE_CURRENT_SOURCE_DIR}/${dir})
          set(install_dirs include/${target})
        elseif(dir MATCHES "^\\.\\./include$")
          # Take into account all files and directories under ../include. The folder "include"
          # cannot be used directly in target_sources as it is also the base directory
          file(
            GLOB_RECURSE subdirectories_and_files
            RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}
            ${dir}/*.h ${dir}/*.hh ${dir}/*.hpp
          )
          set(base_directory ${CMAKE_CURRENT_SOURCE_DIR}/${dir})
          set(install_dirs include/${target})

        elseif("${dir}" MATCHES "^include/")
          # Take into account directories like include/<dirname>
          set(subdirectories_and_files ${dir})
          set(base_directory ${CMAKE_CURRENT_SOURCE_DIR}/include)
          file(RELATIVE_PATH install_dirs "${CMAKE_CURRENT_SOURCE_DIR}/include"
               "${CMAKE_CURRENT_SOURCE_DIR}/${dir}"
          )
          set(install_dirs "include/${target}/${install_dirs}")

        else()
          # Take into account directories that are not inside "include/" They will be "moved" inside
          # the include directory in the install folder.
          file(
            GLOB_RECURSE subdirectories_and_files
            RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}
            ${dir}/*.h ${dir}/*.hh ${dir}/*.hpp
          )
          set(base_directory ${CMAKE_CURRENT_SOURCE_DIR}/${dir})
          set(install_dirs include/${target})
        endif()

        # Select files and directories to copy when installing
        if(subdirectories_and_files)
          target_sources(
            ${target}
            PUBLIC FILE_SET
                   HEADERS
                   TYPE
                   HEADERS
                   BASE_DIRS
                   ${base_directory}
                   FILES
                   "${subdirectories_and_files}"
          )
        endif()

        # Re-build the install interface with only relative pathnames
        target_include_directories(${target} INTERFACE $<INSTALL_INTERFACE:${install_dirs}>)
      endif()
    endforeach()

  endif()

  # Argument DESTINATION is supported for each target type and install has to be called once

  # cmake-lint: disable=E1122
  install(
    TARGETS ${target}
    OPTIONAL
    EXPORT ${target}-config
    ARCHIVE DESTINATION lib/${CMAKE_LIBRARY_ARCHITECTURE}/${target}
            FILE_SET HEADERS
            DESTINATION include/${target}
  )

  install(EXPORT ${target}-config DESTINATION lib/${CMAKE_LIBRARY_ARCHITECTURE}/${target}/cmake)
endfunction()

# Shortcut macro to check set a variable if not already set
macro(SET_IF_NOT_SET var value)
  if(NOT ${var})
    set(${var} ${value})
  endif()
endmacro()

# qorvo_generate_config_file - Helper for processing Kconfig file into .config file.
#
# This function utilizes olddefconfig program to generate .config file from the input written in
# Kconfig language. File will be saved in CMAKE_BINARY_DIR.
#
# Parameters: kconfig_file: path to Kconfig file.
function(qorvo_generate_config_file kconfig_file)
  _check_defconfig_package_installed()
  set(config_file "${CMAKE_BINARY_DIR}/.config")
  message(CHECK_START "Generate default '${config_file}' file ${kconfig_file}")
  execute_process(
    COMMAND ${Python_EXECUTABLE} -m olddefconfig ${kconfig_file}
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    ERROR_VARIABLE GENERATION_ERROR
  )
  if(GENERATION_ERROR)
    message(CHECK_FAIL "generation failure")
    message(FATAL_ERROR ${GENERATION_ERROR})
  else()
    message(CHECK_PASS "generation successful")
  endif()
endfunction()

# qorvo_load_minimal_config_options - Helper for building set of options from default configuration.
#
# Parameters:
#
# * KCONFIG_FILE: path to Kconfig file.
# * DEFCONFIG_FILE: path to default configuration file.
#
# For reminder, a default configuration can contain only a piece of KConfig definitions.
function(qorvo_load_minimal_config_options)
  set(prefix ARGS)
  set(options)
  set(oneValueArgs KCONFIG_FILE DEFCONFIG_FILE)
  set(multiValueArgs)
  cmake_parse_arguments(ARGS "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

  _check_defconfig_package_installed()
  message(CHECK_START "Generate '${CMAKE_BINARY_DIR}/.config' from defconfig file")
  execute_process(
    COMMAND ${Python_EXECUTABLE} -m defconfig ${ARGS_DEFCONFIG_FILE} --kconfig ${ARGS_KCONFIG_FILE}
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR} COMMAND_ECHO NONE
    ERROR_VARIABLE GENERATION_ERROR
  )
  if(GENERATION_ERROR)
    message(CHECK_FAIL "Config generation failure")
    message(FATAL_ERROR ${GENERATION_ERROR})
  endif()
  message(CHECK_PASS "Config generation successful")
  _generate_cmake_vars_from_config_file("${CMAKE_BINARY_DIR}/.config")
endfunction()

# qorvo_retrieve_config_options - helper for building set of options.
#
# If .config file exists, its values are set in PARENT_SCOPE. If there is no .config in
# CMAKE_BINARY_DIR, helper looks for it in CMAKE_CURRENT_SOURCE_DIR. If both don't exist, .config is
# generated from given Kconfig default values. Config file can be passed also as CONFIG_FILE
# parameter.
#
# Parameters: KCONFIG_FILE: path to Kconfig file. CONFIG_FILE: path to .config file.
#
function(qorvo_retrieve_config_options)
  # cmake-lint: disable=R0912,R0915
  if(QORVO_DISABLE_KCONFIG)
    return()
  endif()
  set(prefix ARGS)
  set(options)
  set(oneValueArgs KCONFIG_FILE CONFIG_FILE)
  set(multiValueArgs)
  cmake_parse_arguments(ARGS "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

  if(NOT ${prefix}_KCONFIG_FILE)
    set(kconfig_file "${CMAKE_CURRENT_SOURCE_DIR}/Kconfig")
  else()
    set(kconfig_file ${${prefix}_KCONFIG_FILE})
  endif()

  message(CHECK_START "Looking for \"${kconfig_file}\" file")
  if(EXISTS ${kconfig_file})
    message(CHECK_PASS "found")
  else()
    message(CHECK_FAIL "not found")
    message(FATAL_ERROR "Kconfig file is missing, unable to set options")
  endif()

  if(NOT ${prefix}_CONFIG_FILE)
    message(CHECK_START "Looking for '.config' file in build directory '${CMAKE_BINARY_DIR}'")
    file(GLOB_RECURSE configfile_list "${CMAKE_BINARY_DIR}/.config")

    if(configfile_list)
      list(POP_FRONT configfile_list config_file)
      message(CHECK_PASS "found '${config_file}")
    else()
      message(CHECK_FAIL "not found")
      message(CHECK_START "Looking for '.config' file in source directory
        '${CMAKE_CURRENT_SOURCE_DIR}'"
      )
      file(GLOB configfile_list "${CMAKE_CURRENT_SOURCE_DIR}/.config")
      if(configfile_list)
        list(POP_FRONT configfile_list config_file)
        message(CHECK_PASS "found '${config_file}")
      else()
        message(CHECK_FAIL "not found - generating from kconfig default values")
        qorvo_generate_config_file(${kconfig_file})
        set(config_file "${CMAKE_BINARY_DIR}/.config")
      endif()
    endif()
  else()
    set(config_file ${${prefix}_CONFIG_FILE})
  endif()
  _generate_cmake_vars_from_config_file(${config_file})
endfunction()

#
# qorvo_check_required_parameters - helper to check that required parameters of a function have been
# given. It shall be used with cmake_parse_arguments.
#
# Parameters:
#
# * prefix: prefix that has been set by cmake_parse_arguments.
# * ARGN: a list of argument to check.
#
function(qorvo_check_required_parameters prefix)
  if(NOT ARGN)
    message(FATAL_ERROR "At least one parameter is required in addition to the prefix")
  endif()
  foreach(var ${ARGN})
    if(NOT DEFINED ${prefix}_${var})
      message(FATAL_ERROR "${var} parameter is required")
    endif()
  endforeach()
endfunction()

# qorvo_initialize_poetry_based_generator - helper to initialize poetry based generator.
#
# Parameters:
#
# * NAME: name of the generator.
# * PATH: path where the generator is stored.
#
function(qorvo_initialize_poetry_based_generator)
  find_package(poetry 1.3.2...1.8.3 REQUIRED)
  set(options)
  set(oneValueArgs NAME PATH)
  set(multiValueArgs)
  set(requiredArgs NAME)
  set(prefix ARGS)
  cmake_parse_arguments(${prefix} "" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})
  qorvo_check_required_parameters(${prefix} ${requiredArgs})

  # cmake-lint: disable=C0103
  if(NOT ${prefix}_PATH)
    # Have to disable formatting here because of the name must use uppercase.

    # cmake-lint: disable=C0103
    set(${prefix}_PATH ".")
  endif()
  get_property(generator_init GLOBAL PROPERTY ${${prefix}_NAME}_GENERATOR_INITIALIZED)

  if(NOT DEFINED generator_init OR NOT generator_init STREQUAL "DONE")
    message(
      STATUS "Running '${poetry_EXECUTABLE} install -C ${${prefix}_PATH}' to install dependencies"
    )
    # The command below is needed in order to prevent poetry from using the compiler set by cmake to
    # build the dependencies. It also avoid any prompt from keyring that can block the build.
    execute_process(
      COMMAND
        ${CMAKE_COMMAND} -E env --unset=CC --unset=CXX --unset=VIRTUAL_ENV
        POETRY_VIRTUALENVS_PATH=${CMAKE_BINARY_DIR}/poetry
        PYTHON_KEYRING_BACKEND=keyring.backends.null.Keyring ${poetry_EXECUTABLE} install -C
        ${${prefix}_PATH} RESULTS_VARIABLE results
      OUTPUT_VARIABLE output
      ERROR_VARIABLE error
    )

    foreach(res ${results})
      if(NOT res EQUAL 0)
        message(
          FATAL_ERROR
            "Failed to install dependencies of poetry based generator named ${${prefix}_NAME}:
          ${output} ${error}"
        )
      endif()
    endforeach()
    set_property(GLOBAL PROPERTY ${${prefix}_NAME}_GENERATOR_INITIALIZED "DONE")
  else()
    message(DEBUG "Poetry based generator named ${${prefix}_NAME} is already installed")
  endif()
endfunction()

# qorvo_run_poetry_based_generator - helper to run poetry based generator. This function will
# install dependencies and run a code generator using poetry.
#
# Parameters:
#
# * NAME: name of the generator.
# * PATH: path where the generator is stored.
# * ARGS: arguments to pass to the generator.
# * OUTPUT: output of the generator.
# * COMMENT: comment to display running the generator.
# * DEPENDS: dependencies of the generator.
#
function(qorvo_run_poetry_based_generator)
  set(oneValueArgs NAME PATH COMMENT)
  set(multiValueArgs ARGS OUTPUT DEPENDS)
  set(requiredArgs NAME OUTPUT)
  set(prefix ARGS)
  cmake_parse_arguments(${prefix} "" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})
  qorvo_check_required_parameters(${prefix} ${requiredArgs})
  # cmake-lint: disable=C0103
  if(NOT ${prefix}_PATH)
    # Have to disable formatting here because of the name must use uppercase.

    # cmake-lint: disable=C0103
    set(${prefix}_PATH ".")
  endif()

  get_property(generator_init GLOBAL PROPERTY ${${prefix}_NAME}_GENERATOR_INITIALIZED)
  if(NOT DEFINED generator_init OR NOT generator_init STREQUAL "DONE")
    message(FATAL_ERROR "Poetry based generator named ${${prefix}_NAME} has not been initialized")
  endif()

  set(generator_command
      ${CMAKE_COMMAND} -E env --unset=VIRTUAL_ENV
      POETRY_VIRTUALENVS_PATH=${CMAKE_BINARY_DIR}/poetry ${poetry_EXECUTABLE} run -C
      ${${prefix}_PATH} -- ${${prefix}_NAME} ${${prefix}_ARGS}
  )
  list(JOIN generator_command " " gen_command_str)
  message(STATUS "Build will run '${gen_command_str}'")

  add_custom_command(
    OUTPUT ${${prefix}_OUTPUT}
    COMMENT ${${prefix}_COMMENT}
    DEPENDS ${${prefix}_DEPENDS}
    COMMAND ${generator_command}
    COMMAND_EXPAND_LISTS VERBATIM
  )
endfunction()

# Enable only one CONFIG flags to be similar to KConfig.
function(qorvo_enable_component component impl)
  unset(CONFIG_Q_${component} PARENT_SCOPE)
  get_cmake_property(variableNames VARIABLES)
  foreach(variableName ${variableNames})
    if(variableName MATCHES "^CONFIG_Q_${component}_IMPL_.*")
      unset(${variableName} PARENT_SCOPE)
    endif()
  endforeach()
  set(CONFIG_Q_${component}_IMPL_${impl}
      TRUE
      PARENT_SCOPE
  )
  set(CONFIG_Q_${component}
      TRUE
      PARENT_SCOPE
  )
endfunction()

# This function enables iwyu on specified target using cmake native support.
#
# Parameters:
#
# * TARGETS: list of targets to enable iwyu on.
# * WARNINGS_AS_ERRORS: if set to ON, considers warnings as errors.
#
function(qorvo_target_enable_iwyu)
  set(options)
  set(oneValueArgs WARNINGS_AS_ERRORS)
  set(multiValueArgs TARGETS)
  set(requiredArgs TARGETS)
  set(prefix ARGS)
  cmake_parse_arguments(${prefix} "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})
  qorvo_check_required_parameters(${prefix} ${requiredArgs})

  get_property(iwyu GLOBAL PROPERTY IWYU)
  if(NOT iwyu)

    find_program(iwyu NAMES include-what-you-use iwyu REQUIRED)

    if(NOT iwyu-NOTFOUND)
      execute_process(COMMAND ${iwyu} --version OUTPUT_VARIABLE iwyu_output)
      string(REGEX MATCH "include-what-you-use 0\.18.*" iwyu_valid_version ${iwyu_output})
      set(iwyu-NOTFOUND NOT iwyu_valid_version)
    endif()
    if(iwyu-NOTFOUND)
      message(
        FATAL_ERROR
          "
        Could not find the 'include-what-you-use ${IWYU_VERSION}'.
        please ensure it is installed and available in your path.
      "
      )
    endif()
    set_property(GLOBAL PROPERTY IWYU ${iwyu})
  endif()

  set(cmd_line ${iwyu} -Xiwyu --mapping_file=${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../iwyu/gtest.imp)
  if(${${prefix}_WARNINGS_AS_ERRORS})
    list(APPEND cmd_line -Xiwyu --error=1)
  endif()

  set_target_properties(
    ${${prefix}_TARGETS} PROPERTIES C_INCLUDE_WHAT_YOU_USE "${cmd_line}" CXX_INCLUDE_WHAT_YOU_USE
                                                                         "${cmd_line}"
  )
endfunction()

# This function enables iwyu on specified target but in a deferred call. This is useful to get the
# result of the analysis in a file.
#
# This function is currently not used in the code but it is kept for future use.
#
# Parameters:
#
# * TARGETS: list of targets to enable iwyu on.
# * WARNINGS_AS_ERRORS: if set to ON, considers warnings as errors.
#
function(qorvo_target_enable_iwyu_deferred)
  set(options)
  set(oneValueArgs WARNINGS_AS_ERRORS)
  set(multiValueArgs TARGETS)
  set(requiredArgs TARGETS)
  set(prefix ARGS)
  cmake_parse_arguments(${prefix} "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})
  qorvo_check_required_parameters(${prefix} ${requiredArgs})

  # This function simply store the targets that shall be processed by iwyu and setup a deferred call
  # to the tool. The call well be made at the end of the configure phase.
  set_property(GLOBAL APPEND PROPERTY IWYU_TARGETS ${${prefix}_TARGETS})

  # Check if the deferred call is already set. If not, we set it.
  cmake_language(DEFER DIRECTORY ${CMAKE_SOURCE_DIR} GET_CALL iwyu_report defer_call_set)
  if(NOT defer_call_set)
    # the nested call to cmake_language is needed to make cmake evaluate the variable
    # ${${prefix}_WARNINGS_AS_ERRORS} right now otherwise the variable is evaluated at the time of
    # the call to produce_iwyu_report is made.
    cmake_language(
      EVAL CODE "cmake_language(DEFER DIRECTORY ${CMAKE_SOURCE_DIR} ID iwyu_report
      CALL produce_iwyu_report WARNINGS_AS_ERRORS ${${prefix}_WARNINGS_AS_ERRORS})"
    )
  endif()
endfunction()

# This function produces the iwyu report. It is called at the end of the configure phase.
#
# Parameters:
#
# * WARNINGS_AS_ERRORS: if set to ON, considers warnings as errors.
# * ARGN: arguments to pass to the iwyu
#
function(produce_iwyu_report)
  set(options)
  set(oneValueArgs WARNINGS_AS_ERRORS)
  set(multiValueArgs)
  set(requiredArgs)
  set(prefix ARGS)
  cmake_parse_arguments(${prefix} "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

  # searching for iwyu_tool that will be ran.
  get_property(iwyu_tool GLOBAL PROPERTY IWYU_TOOL)
  if(NOT iwyu_tool)

    find_program(iwyu_tool NAMES iwyu_tool.py REQUIRED)

    if(iwyu_tool-NOTFOUND)
      message(
        FATAL_ERROR
          "
        Could not find the 'iwyu_tool.py'.
        please ensure it is installed and available in your path.
      "
      )
    endif()
    set_property(GLOBAL PROPERTY IWYU_TOOL ${iwyu_tool})
  endif()

  # searching for iwyu targets that will processed.
  get_property(iwyu_targets GLOBAL PROPERTY IWYU_TARGETS)

  # list all sources from the targets to process
  foreach(target ${iwyu_targets})
    get_target_property(sources ${target} SOURCES)
    get_target_property(source_dir ${target} SOURCE_DIR)
    if(NOT sources STREQUAL sources-NOTFOUND)
      # IWYU needs the full path to the source files in order to work so we need to add the source
      # directory to the source files if the source file is not absolute.
      foreach(source ${sources})
        if(IS_ABSOLUTE ${source})
          list(APPEND sources_to_check ${source})
        else()
          list(APPEND sources_to_check ${source_dir}/${source})
        endif()
      endforeach()
    endif()
  endforeach()

  set(cmd_line
      ${iwyu_tool}
      -p
      ${CMAKE_BINARY_DIR}/compile_commands.json
      ${sources_to_check}
      --
      -Xiwyu
      --mapping_file=${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../iwyu/gtest.imp
  )

  # Creating a shell script to run iwyu_tool is necessary because the result of the command shall be
  # the result of iwyu_tool and not the result of tee. This is done with the command set -o
  # pipefail. As this command is not supported by sh and because CMake uses sh to run commands, we
  # use a generated script. fails.
  set(script_file ${CMAKE_BINARY_DIR}/run_iwyu.sh)
  file(
    GENERATE
    OUTPUT ${script_file}
    CONTENT
      "#!/bin/bash
    set -o pipefail
    $<LIST:JOIN,${cmd_line}, > $<$<BOOL:${${prefix}_WARNINGS_AS_ERRORS}>:-Xiwyu --error=1> |\
    tee ${CMAKE_BINARY_DIR}/iwyu_report.txt"
      FILE_PERMISSIONS
      OWNER_READ
      OWNER_WRITE
      OWNER_EXECUTE
  )

  add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/iwyu_report.txt
    COMMAND ${script_file}
    DEPENDS ${iwyu_targets}
    COMMENT "Run iwyu tool to generate report"
  )

  add_custom_target(
    iwyu-report ALL
    DEPENDS ${CMAKE_BINARY_DIR}/iwyu_report.txt
    COMMENT "Create iwyu report"
  )
endfunction()

# This function enables clang_tidy on specified targets
#
# Parameters:
#
# * TARGETS: list of targets to enable clang_tidy on.
# * WARNINGS_AS_ERRORS: if set to ON, considers warnings as errors.
#
function(qorvo_target_enable_clang_tidy)
  set(options)
  set(oneValueArgs WARNINGS_AS_ERRORS)
  set(multiValueArgs TARGETS OPTIONS)
  set(requiredArgs TARGETS)
  set(prefix ARGS)
  cmake_parse_arguments(${prefix} "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})
  qorvo_check_required_parameters(${prefix} ${requiredArgs})

  get_property(clang_tidy GLOBAL PROPERTY CLANG_TIDY)
  if(NOT clang_tidy)
    find_program(clang_tidy NAMES clang-tidy-20 REQUIRED)
    if(clang_tidy-NOTFOUND)
      message(FATAL_ERROR "Could not find the 'clang-tidy-20',
          please ensure it is installed and available in your path."
      )
    endif()
    set_property(GLOBAL PROPERTY CLANG_TIDY ${clang_tidy})
  endif()

  set(cmd_line ${clang_tidy})

  if(${${prefix}_WARNINGS_AS_ERRORS})
    list(APPEND cmd_line --warnings-as-errors=*)
  endif()

  list(APPEND cmd_line ${${prefix}_OPTIONS})

  set_target_properties(
    ${${prefix}_TARGETS} PROPERTIES C_CLANG_TIDY "${cmd_line}" CXX_CLANG_TIDY "${cmd_line}"
  )
endfunction()

# This function enables sanitizers on specified targets
#
# Parameters:
#
# * TARGETS: list of targets to enable sanitizers on.
#
function(qorvo_target_enable_sanitizers)
  set(sanitizing_options -fsanitize=undefined -fsanitize=leak -fsanitize=address
                         -fno-sanitize-recover=all
  )
  foreach(target ${ARGV})
    get_target_property(target_type ${target} TYPE)
    if(NOT target_type STREQUAL "INTERFACE_LIBRARY" AND NOT target_type STREQUAL "UTILITY")
      target_compile_options(${target} PRIVATE ${sanitizing_options})
      target_link_options(${target} PUBLIC ${sanitizing_options})
    endif()
  endforeach()
endfunction()

# This function manages code quality tools on specified targets
#
# Parameters:
#
# * TARGETS: list of targets to enable code quality tools on.
# * TOOLS: A list of tools to activate on the targets.
# * WARNINGS_AS_ERRORS: if set to ON, considers warnings as errors.
#
function(qorvo_setup_code_quality_tools)
  set(options "")
  set(oneValueArgs WARNINGS_AS_ERRORS)
  set(multiValueArgs TARGETS TOOLS)
  set(requiredArgs TARGETS)
  set(prefix ARGS)
  cmake_parse_arguments(${prefix} "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})
  qorvo_check_required_parameters(${prefix} ${requiredArgs})
  foreach(tool ${${prefix}_TOOLS})
    if(tool STREQUAL "clang-tidy")
      qorvo_target_enable_clang_tidy(
        TARGETS ${${prefix}_TARGETS} WARNINGS_AS_ERRORS ${${prefix}_WARNINGS_AS_ERRORS}
      )
    elseif(tool STREQUAL "iwyu")
      qorvo_target_enable_iwyu(
        TARGETS ${${prefix}_TARGETS} WARNINGS_AS_ERRORS ${${prefix}_WARNINGS_AS_ERRORS}
      )
    elseif(tool STREQUAL "sanitizers")
      qorvo_target_enable_sanitizers(${${prefix}_TARGETS})
    else()
      message(WARNING "The tool ${tool} is not supported")
    endif()
  endforeach()
endfunction()

# This function adds common options used for all qorvo targets
#
# Parameters:
#
# * Unnamed: list of targets to set the common options to.
#
function(qorvo_apply_common_target_options)
  foreach(target ${ARGV})
    get_target_property(target_type ${target} TYPE)
    if(NOT target_type STREQUAL "INTERFACE_LIBRARY" AND NOT target_type STREQUAL "UTILITY")
      target_compile_options(
        ${target} PRIVATE -Werror -Wall -Wextra -Wno-unused-parameter
                          -Wno-missing-field-initializers -Wno-error=deprecated-declarations
      )
      # When Zephyr is built, remove compilation warning -Wundef and -Wdeclaration-after-statement
      # from project compilation options
      #
      # * Multiple "ISO C90 forbids mixed declarations and code" in Zephyr. So don't set option
      #   "-Wdeclaration-after-statement" in that case.
      # * About -Wundef not supported (Will be fixed with UWB-13017): That raise a compilation error
      #   in Zephyr source code. In /deps/zephyr/include/zephyr/kernel/thread.h:212 There is a '#if
      #   __cplusplus' instead of '#if defined(__cplusplus)' Once occurrence found by git grep.
      if(NOT DEFINED ZEPHYR_BASE)
        target_compile_options(
          ${target} PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wdeclaration-after-statement> -Wundef
        )
      else()
        target_compile_options(
          ${target} PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wno-declaration-after-statement> -Wno-undef
                            -Wno-cpp
        )
      endif()
    endif()
  endforeach()
  set_target_properties(${ARGV} PROPERTIES CXX_STANDARD 17 C_STANDARD 11)
endfunction()

# A function to add linker source to the zephyr target
#
# It is applicable to zephyr only.
#
function(qlinker_sources)
  if(DEFINED ZEPHYR_BASE)
    zephyr_linker_sources(${ARGV})
  else()
    message(FATAL_ERROR "qlinker_sources is not supported outside Zephyr")
  endif()
endfunction()

# This function install the given target
#
# Parameters:
#
# * TARGETS: list of targets to install.
# * PACKAGE: the package name to use for the installed files.
#
function(qorvo_install_targets)
  set(options "")
  set(oneValueArgs PACKAGE)
  set(multiValueArgs TARGETS)
  set(requiredArgs TARGETS)
  set(prefix ARGS)
  cmake_parse_arguments(${prefix} "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})
  qorvo_check_required_parameters(${prefix} ${requiredArgs})
  # cmake-lint: disable=E1122
  install(
    TARGETS ${${prefix}_TARGETS}
    EXPORT ${${prefix}_PACKAGE}-config
    ARCHIVE DESTINATION lib/${CMAKE_LIBRARY_ARCHITECTURE}/${${prefix}_PACKAGE}
            FILE_SET HEADERS
            DESTINATION include
  )

  # Install the cmake file
  install(EXPORT ${${prefix}_PACKAGE}-config
          DESTINATION lib/${CMAKE_LIBRARY_ARCHITECTURE}/${${prefix}_PACKAGE}/cmake
  )
endfunction()
