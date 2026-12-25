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
