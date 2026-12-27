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
# Authored v4.4 profile for #3217. The library supports UTF (2) and
# compressed ASCII, binary and UTF (0x10000..0x10002) as extensions.
# Require all four labels and a single noncompliance for the byte-swapped
# binary flag in aapy. PASS_REGULAR_EXPRESSION allows the expected exit 1.
iccdev_add_cli_test(iccdev.issue-3217-data-flags iccDumpProfile
  -v 1 Build/Cmake/Testing/Issues/3217/data-flags.icc ALL)
string(CONCAT _issue_3217_dump
  "UTF-8 Data:.*Compressed Ascii Data:.*Compressed Binary Data:.*Compressed UTF-8 Data:"
  ".*Binary data [(]apparent byte-swapped flag 0x01000000[)].*03 00"
  ".*NonCompliant! [^\n]*aapy[^\n]*Invalid data flag 0x01000000")
set_tests_properties(iccdev.issue-3217-data-flags PROPERTIES
  PASS_REGULAR_EXPRESSION "${_issue_3217_dump}"
  FAIL_REGULAR_EXPRESSION "NonCompliant!.*NonCompliant!|Warning!|Error!|Unable to parse")
include("${CMAKE_CURRENT_LIST_DIR}/Issues/3245.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Issues/3254.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Issues/3258.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Issues/3260.cmake")
add_executable(iccV5D50Test "${CMAKE_CURRENT_LIST_DIR}/V5D50.cpp")
target_link_libraries(iccV5D50Test PRIVATE ${TARGET_LIB_ICCPROFLIB})
if(NOT WIN32)
  set_target_properties(iccV5D50Test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
endif()
iccdev_add_cli_test(iccdev.v5-d50-pcc iccV5D50Test)
include("${CMAKE_CURRENT_LIST_DIR}/ToolCoverage.cmake")
