if(CMAKE_SCRIPT_MODE_FILE)
  file(READ "${ICCDEV_PADDING_PROFILE}" _hex HEX)
  string(LENGTH "${_hex}" _hex_size)
  math(EXPR _size "${_hex_size} / 2")
  function(padding_u32 pos result)
    math(EXPR _end "${pos} + 4")
    if(pos LESS 0 OR _end GREATER _size)
      message(FATAL_ERROR "Truncated ICC field at byte ${pos}")
    endif()
    math(EXPR _pos "${pos} * 2")
    string(SUBSTRING "${_hex}" ${_pos} 8 _word)
    math(EXPR _value "0x${_word}")
    set(${result} "${_value}" PARENT_SCOPE)
  endfunction()

  # ICC.1:2022 7.1.2 requires four-byte starts, NULL padding and a padded EOF.
  padding_u32(0 _declared)
  padding_u32(8 _version)
  math(EXPR _remainder "${_size} % 4")
  if(NOT _declared EQUAL _size OR _remainder OR
     _version LESS 0x04000000 OR NOT _version LESS 0x05000000)
    message(FATAL_ERROR "Expected a complete, four-byte-aligned v4 profile")
  endif()
  padding_u32(128 _count)
  math(EXPR _directory_end "132 + 12 * ${_count}")
  if(NOT _count OR _directory_end GREATER _size)
    message(FATAL_ERROR "Invalid tag table")
  endif()
  set(_record 132)
  set(_last_end ${_directory_end})
  set(_padded 0)
  set(_curve_found FALSE)
  while(_record LESS _directory_end)
    padding_u32(${_record} _signature)
    math(EXPR _offset_pos "${_record} + 4")
    math(EXPR _size_pos "${_record} + 8")
    padding_u32(${_offset_pos} _offset)
    padding_u32(${_size_pos} _length)
    if(_signature EQUAL 0x6b545243) # kTRC
      # ICC.1:2022 Table 35 and 7.3.5 exclude two alignment bytes from size.
      math(EXPR _count_pos "${_offset} + 8")
      padding_u32(${_offset} _type)
      padding_u32(${_count_pos} _entries)
      if(NOT _type EQUAL 0x63757276 OR NOT _entries EQUAL 1 OR NOT _length EQUAL 14)
        message(FATAL_ERROR "One-entry curveType must contain 14 data bytes")
      endif()
      set(_curve_found TRUE)
    endif()
    math(EXPR _end "${_offset} + ${_length}")
    math(EXPR _aligned "${_offset} % 4")
    math(EXPR _padding "(4 - ${_end} % 4) % 4")
    math(EXPR _padded_end "${_end} + ${_padding}")
    if(_aligned OR _offset LESS _directory_end OR NOT _length OR _padded_end GREATER _size)
      message(FATAL_ERROR "Misaligned or out-of-bounds tag at ${_offset}")
    endif()
    if(_padding)
      math(EXPR _start "${_end} * 2")
      math(EXPR _bytes "${_padding} * 2")
      string(SUBSTRING "${_hex}" ${_start} ${_bytes} _pad)
      if(NOT _pad MATCHES "^0+$")
        message(FATAL_ERROR "Nonzero tag padding at byte ${_end}")
      endif()
      math(EXPR _padded "${_padded} + 1")
    endif()
    if(_end GREATER _last_end)
      set(_last_end ${_end})
    endif()
    math(EXPR _record "${_record} + 12")
  endwhile()
  math(EXPR _eof "(${_last_end} + 3) / 4 * 4")
  if(NOT _curve_found OR NOT _eof EQUAL _size OR _padded LESS 3 OR _last_end EQUAL _size)
    message(FATAL_ERROR "Expected inter-tag padding and final padding through EOF")
  endif()
  message(STATUS "Verified ${_padded} zero padding regions, including the final tag")
  return()
endif()

# Both Gray profiles have 6f 67 after kTRC at byte 194. Validation exits 0 for v2 and 1 for v4.
# ICC.1:2001-04 6.2.2-3 leaves v2 padding values undefined.
iccdev_add_cli_test(iccdev.issue-3254-v2-padding iccDumpProfile -v Build/Cmake/Testing/Issues/3254/gray-v2-padding.icc)
set_tests_properties(iccdev.issue-3254-v2-padding PROPERTIES
  FAIL_REGULAR_EXPRESSION "Warning!|NonCompliant!|Critical Error|Unable to parse")

# Require exit 0 and reject reported warnings or failures.
iccdev_add_cli_test(iccdev.issue-3254-v2-pawg iccPawgReport Build/Cmake/Testing/Issues/3254/gray-v2-padding.icc)
set_tests_properties(iccdev.issue-3254-v2-pawg PROPERTIES
  FAIL_REGULAR_EXPRESSION "\\[FAIL\\]|\\[WARN\\]|IccProfLib parse failed")

# ICC.1:2001-12 clause 6 requires zero padding, including after the last tag.
iccdev_add_cli_test(iccdev.issue-3254-v4-padding iccDumpProfile -v Build/Cmake/Testing/Issues/3254/gray-v4-padding.icc)
set_tests_properties(iccdev.issue-3254-v4-padding PROPERTIES
  PASS_REGULAR_EXPRESSION "Profile violates ICC specification for version 4[.]00.*grayTRCTag padding bytes [(]offset 194, 2 bytes[)].*copyrightTag padding bytes [(]offset 298, 2 bytes[)]"
  FAIL_REGULAR_EXPRESSION "Profile is valid|Warning!|Critical Error|Unable to parse")

# The TIFF writer validates the profile in memory before embedding it.
iccdev_add_cli_test(iccdev.issue-3254-v4-memory iccSpecSepToTiff "${_iccdev_test_output}/issue-3254-v4.tif" 0 0 Testing/Spectral/gray/minwhite_ 1 1 1 Build/Cmake/Testing/Issues/3254/gray-v4-padding.icc)
set_tests_properties(iccdev.issue-3254-v4-memory PROPERTIES
  PASS_REGULAR_EXPRESSION "Profile validation detail: NonCompliant! - Tag grayTRCTag padding bytes [(]offset 194, 2 bytes[)] are not all zero[.]"
  FAIL_REGULAR_EXPRESSION "ICC profile accepted|Image successfully written")

iccdev_add_cli_test(iccdev.issue-3254-v4-pawg iccPawgReport Build/Cmake/Testing/Issues/3254/gray-v4-padding.icc)
set_tests_properties(iccdev.issue-3254-v4-pawg PROPERTIES
  PASS_REGULAR_EXPRESSION "FAIL] S6 .*non-zero tag padding at offset 194"
  FAIL_REGULAR_EXPRESSION "no PAWG failures|IccProfLib parse failed")

set(_padding_profile "${_iccdev_test_output}/issue-3254-written-v4.icc")
iccdev_add_cli_test(iccdev.issue-3254-write-v4 iccFromXml
  "${CMAKE_CURRENT_LIST_DIR}/3254/gray-v4-padding.xml" "${_padding_profile}")
set_tests_properties(iccdev.issue-3254-write-v4 PROPERTIES FIXTURES_SETUP written-v4-padding)
add_test(NAME iccdev.issue-3254-written-padding
  COMMAND "${CMAKE_COMMAND}" "-DICCDEV_PADDING_PROFILE:FILEPATH=${_padding_profile}"
    -P "${CMAKE_CURRENT_LIST_FILE}")
set_tests_properties(iccdev.issue-3254-written-padding PROPERTIES
  FIXTURES_REQUIRED written-v4-padding TIMEOUT 15)
