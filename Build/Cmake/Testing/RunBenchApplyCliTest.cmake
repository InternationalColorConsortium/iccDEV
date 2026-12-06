#################################################################################
# Shared command-line contract driver
# Copyright (c) 2026 The International Color Consortium.
#                                        All rights reserved.
#################################################################################

# Shared command-line outcome driver. Check both exit status and expected output.

cmake_minimum_required(VERSION 3.18...3.29)

if(NOT DEFINED LABEL OR "${LABEL}" STREQUAL "")
  set(LABEL "cli-outcome")
endif()

foreach(_required TOOL EXPECT_EXIT)
  if(NOT DEFINED ${_required} OR "${${_required}}" STREQUAL "")
    message(FATAL_ERROR "[${LABEL}] ${_required} not set")
  endif()
endforeach()

if(NOT EXISTS "${TOOL}")
  message(FATAL_ERROR "[${LABEL}] tool not found: ${TOOL}")
endif()

if(NOT EXPECT_EXIT STREQUAL "zero" AND NOT EXPECT_EXIT STREQUAL "nonzero")
  message(FATAL_ERROR
    "[${LABEL}] EXPECT_EXIT must be 'zero' or 'nonzero', got '${EXPECT_EXIT}'")
endif()

# A negative test must identify the refusal; any nonzero status alone is ambiguous.
if(EXPECT_EXIT STREQUAL "nonzero"
   AND (NOT DEFINED EXPECT_MATCH OR "${EXPECT_MATCH}" STREQUAL ""))
  message(FATAL_ERROR
    "[${LABEL}] EXPECT_EXIT=nonzero requires EXPECT_MATCH: a bare"
    " nonzero exit does not distinguish the refusal under test from a crash"
    " or a missing runtime library")
endif()

# Run the tool once and assert its status.
function(icc_run_tool_once _args _tag _out_var)
  execute_process(
    COMMAND "${TOOL}" ${_args}
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _stdout
    ERROR_VARIABLE  _stderr
  )

  set(_out "${_stdout}${_stderr}")

  message(STATUS "[${LABEL}] ${_tag}: ${TOOL} ${_args}")
  message(STATUS "[${LABEL}] ${_tag}: exit=${_result}")
  message(STATUS "[${LABEL}] ${_tag}: output:\n${_out}")

  # A non-numeric RESULT_VARIABLE means the process could not be started at all
  # -- execute_process reports the reason as a string rather than a status. That
  # is a narrower case than it looks: a process that starts and then dies for a
  # missing DLL still yields a number. The EXPECT_MATCH requirement above is what
  # covers that; this check only keeps a failure-to-launch from being read as a
  # status.
  if(NOT _result MATCHES "^-?[0-9]+$")
    message(FATAL_ERROR "[${LABEL}] ${_tag}: tool did not run: ${_result}")
  endif()

  if(EXPECT_EXIT STREQUAL "zero" AND NOT _result EQUAL 0)
    message(FATAL_ERROR
      "[${LABEL}] ${_tag}: expected success, got exit ${_result}")
  endif()

  if(EXPECT_EXIT STREQUAL "nonzero" AND _result EQUAL 0)
    message(FATAL_ERROR
      "[${LABEL}] ${_tag}: expected a nonzero exit, got 0")
  endif()

  set(${_out_var} "${_out}" PARENT_SCOPE)
endfunction()

icc_run_tool_once("${TOOL_ARGS}" "run" _output)

if(DEFINED EXPECT_MATCH AND NOT "${EXPECT_MATCH}" STREQUAL "")
  if(NOT _output MATCHES "${EXPECT_MATCH}")
    message(FATAL_ERROR
      "[${LABEL}] output did not match '${EXPECT_MATCH}'")
  endif()
endif()

foreach(_expected_match IN LISTS EXPECT_MATCHES)
  if(NOT _output MATCHES "${_expected_match}")
    message(FATAL_ERROR
      "[${LABEL}] output did not match '${_expected_match}'")
  endif()
endforeach()

message(STATUS "[${LABEL}] OK")
