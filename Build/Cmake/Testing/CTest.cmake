# Common setup for direct command-line CTests included at the project root.
get_filename_component(_iccdev_test_root "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(_iccdev_test_data "${_iccdev_test_root}/Testing")
set(_iccdev_test_output "${CMAKE_BINARY_DIR}/ctest-output")
file(MAKE_DIRECTORY "${_iccdev_test_output}")

function(iccdev_add_cli_test NAME TARGET)
  if(NOT TARGET "${TARGET}")
    message(FATAL_ERROR "${NAME} requires the ${TARGET} command-line target")
  endif()
  add_test(NAME "${NAME}" COMMAND "$<TARGET_FILE:${TARGET}>" ${ARGN})
  set_tests_properties("${NAME}" PROPERTIES
    WORKING_DIRECTORY "${_iccdev_test_root}"
    TIMEOUT 90)
  if(ENABLE_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/coverage-raw")
    set_tests_properties("${NAME}" PROPERTIES
      ENVIRONMENT "LLVM_PROFILE_FILE=${CMAKE_BINARY_DIR}/coverage-raw/${TARGET}-%p-%m.profraw")
  endif()
endfunction()

# Issue-specific regressions precede the reusable per-tool coverage examples.
include("${CMAKE_CURRENT_LIST_DIR}/Issues/987.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Issues/2385.cmake")
# The #3217 v4.4 profile still decodes all four extensions. Validation
# reports each reserved flag and the byte-swapped aapy flag once (#3282).
iccdev_add_cli_test(iccdev.issue-3217-data-flags iccDumpProfile
  -v 1 Build/Cmake/Testing/Issues/3217/data-flags.icc ALL)
string(CONCAT _issue_3217_dump
  "UTF-8 Data:.*Compressed Ascii Data:.*Compressed Binary Data:.*Compressed UTF-8 Data:"
  ".*Binary data [(]apparent byte-swapped flag 0x01000000[)].*03 00"
  ".*NonCompliant! [^\n]*tutf[^\n]*Reserved data flag 0x00000002"
  ".*NonCompliant! [^\n]*tzac[^\n]*Reserved data flag 0x00010000"
  ".*NonCompliant! [^\n]*tzbi[^\n]*Reserved data flag 0x00010001"
  ".*NonCompliant! [^\n]*tzut[^\n]*Reserved data flag 0x00010002"
  ".*NonCompliant! [^\n]*aapy[^\n]*Invalid data flag 0x01000000")
string(REPEAT "NonCompliant!.*" 6 _issue_3217_extra)
set_tests_properties(iccdev.issue-3217-data-flags PROPERTIES
  PASS_REGULAR_EXPRESSION "${_issue_3217_dump}"
  FAIL_REGULAR_EXPRESSION "${_issue_3217_extra}|Warning!|Error!|Unable to parse")
include("${CMAKE_CURRENT_LIST_DIR}/Issues/3245.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Issues/3254.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Issues/3258.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Issues/3260.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Issues/3291.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Issues/3331.cmake")
foreach(_test IN ITEMS V5D50 Prmg)
  add_executable(icc${_test}Test "${CMAKE_CURRENT_LIST_DIR}/${_test}.cpp")
  target_link_libraries(icc${_test}Test PRIVATE ${TARGET_LIB_ICCPROFLIB})
  if(NOT WIN32)
    set_target_properties(icc${_test}Test PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
  endif()
endforeach()
iccdev_add_cli_test(iccdev.v5-d50-pcc iccV5D50Test)
iccdev_add_cli_test(iccdev.prmg-table-9 iccPrmgTest)
include("${CMAKE_CURRENT_LIST_DIR}/ToolCoverage.cmake")
