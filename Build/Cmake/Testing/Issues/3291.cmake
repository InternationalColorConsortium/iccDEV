if(CMAKE_SCRIPT_MODE_FILE)
  if(NOT DEFINED ICCDEV_REJECTED_PROFILE)
    message(FATAL_ERROR "Missing rejected-profile output path")
  endif()
  if(EXISTS "${ICCDEV_REJECTED_PROFILE}")
    message(FATAL_ERROR "Rejected XML created a binary profile: ${ICCDEV_REJECTED_PROFILE}")
  endif()
  message(STATUS "Rejected CLUT did not create a binary profile")
  return()
endif()

# Original libFuzzer input, unchanged. ICC.2:2023 11.2.4, Table 114 and
# Formula (11) require product(grid) * spectral steps samples, not two.
set(_issue_3291_output "${_iccdev_test_output}/issue-3291-rejected.icc")
add_test(NAME iccdev.issue-3291-clean-output
  COMMAND "${CMAKE_COMMAND}" -E rm -f "${_issue_3291_output}")
set_tests_properties(iccdev.issue-3291-clean-output PROPERTIES
  FIXTURES_SETUP issue-3291-clean-output TIMEOUT 15)
iccdev_add_cli_test(iccdev.issue-3291-clut-rejection iccFromXml
  "${_iccdev_test_root}/.github/ci/test-data/xml-clut-oom-3291.xml"
  "${_issue_3291_output}" -no-file-includes)
set_tests_properties(iccdev.issue-3291-clut-rejection PROPERTIES
  FIXTURES_REQUIRED issue-3291-clean-output
  FIXTURES_SETUP issue-3291-rejected-clut
  TIMEOUT 15
  PASS_REGULAR_EXPRESSION "Number of entries is not equal to the size of the CLUT Table[.]"
  FAIL_REGULAR_EXPRESSION "AddressSanitizer|MemorySanitizer|LeakSanitizer|UndefinedBehaviorSanitizer|runtime error:|out-of-memory|Error allocating|Profile parsed and saved")
# Append so the coverage profile environment set by iccdev_add_cli_test survives.
# The unfixed parser hits these limits before its eventual table-count rejection.
set_property(TEST iccdev.issue-3291-clut-rejection APPEND PROPERTY ENVIRONMENT
  "ASAN_OPTIONS=max_allocation_size_mb=1024"
  "MSAN_OPTIONS=hard_rss_limit_mb=2560:exitcode=86")

add_test(NAME iccdev.issue-3291-no-binary-profile
  COMMAND "${CMAKE_COMMAND}" "-DICCDEV_REJECTED_PROFILE:FILEPATH=${_issue_3291_output}"
    -P "${CMAKE_CURRENT_LIST_FILE}")
set_tests_properties(iccdev.issue-3291-no-binary-profile PROPERTIES
  FIXTURES_REQUIRED issue-3291-rejected-clut TIMEOUT 15)
