# Issue #3260. Sample the BPC transform on a grid that includes RGB mid-gray.
if(NOT CMAKE_SCRIPT_MODE_FILE)
  set(_fogra_link "${_iccdev_test_output}/issue-3260-fogra39.icc")
  iccdev_add_cli_test(iccdev.issue-3260-fogra39-link iccApplyToLink
    "${_fogra_link}" 0 3 0 FOGRA39 0 1 1 1
    "${_iccdev_test_data}/sRGB_v4_ICC_preference.icc" 41
    "${_iccdev_test_data}/Issues/987/Coated_Fogra39L_VIGC_300.icc" 41)
  set_tests_properties(iccdev.issue-3260-fogra39-link PROPERTIES FIXTURES_SETUP fogra39-link)
  add_test(NAME iccdev.issue-3260-fogra39-encoding
    COMMAND "${CMAKE_COMMAND}" "-DPROFILE:FILEPATH=${_fogra_link}" -P "${CMAKE_CURRENT_LIST_FILE}")
  set_tests_properties(iccdev.issue-3260-fogra39-encoding PROPERTIES
    FIXTURES_REQUIRED fogra39-link TIMEOUT 15)
  return()
endif()

# ICC.1:2022 sections 7.2 and 8.6. A DeviceLink's PCS field identifies
# its output space. A2B0 carries the intent recorded in the header.
file(READ "${PROFILE}" _spaces OFFSET 12 LIMIT 12 HEX)
file(READ "${PROFILE}" _intent OFFSET 64 LIMIT 4 HEX)
if(NOT _spaces STREQUAL "6c696e6b52474220434d594b" OR NOT _intent STREQUAL "00000001")
  message(FATAL_ERROR "Expected a media-relative RGB to CMYK DeviceLink")
endif()

file(SIZE "${PROFILE}" _size)
file(READ "${PROFILE}" _count OFFSET 128 LIMIT 4 HEX)
math(EXPR _end "132 + 12 * 0x${_count}")
if(_end GREATER _size)
  message(FATAL_ERROR "Truncated DeviceLink tag table")
endif()
set(_entry 132)
while(_entry LESS _end)
  file(READ "${PROFILE}" _record OFFSET ${_entry} LIMIT 12 HEX)
  if(_record MATCHES "^41324230") # A2B0
    string(SUBSTRING "${_record}" 8 8 _offset)
    string(SUBSTRING "${_record}" 16 8 _length)
    math(EXPR _tag "0x${_offset}")
    math(EXPR _limit "${_tag} + 0x${_length}")
    break()
  endif()
  math(EXPR _entry "${_entry} + 12")
endwhile()
if(NOT DEFINED _tag OR _tag LESS _end OR _limit GREATER _size)
  message(FATAL_ERROR "Missing or out-of-bounds A2B0 tag")
endif()

# ICC.1:2022 Tables 45 and 46. The CLUT offset is relative to the mAB tag.
file(READ "${PROFILE}" _header OFFSET ${_tag} LIMIT 32 HEX)
if(NOT _header MATCHES "^6d4142200000000003040000")
  message(FATAL_ERROR "Expected a three-input, four-output lutAToBType")
endif()
string(SUBSTRING "${_header}" 48 8 _relative)
math(EXPR _clut "${_tag} + 0x${_relative}")
math(EXPR _finish "${_clut} + 20 + 27 * 4 * 2")
file(READ "${PROFILE}" _grid OFFSET ${_clut} LIMIT 20 HEX)
if(_finish GREATER _limit OR NOT _grid STREQUAL "0303030000000000000000000000000002000000")
  message(FATAL_ERROR "Expected a complete 3x3x3 CLUT with two-byte CMYK samples")
endif()

# Section 10.12.3 orders blue fastest, then green, then red. The reference
# values are iccApplyNamedCmm 41/41 results rounded to 16 bits, with one
# code of rounding tolerance. ICC specifies the encoding, not the ink mix.
function(check_node index c m y k)
  math(EXPR _pos "${_clut} + 20 + 8 * ${index}")
  foreach(_expected IN ITEMS ${c} ${m} ${y} ${k})
    file(READ "${PROFILE}" _word OFFSET ${_pos} LIMIT 2 HEX)
    math(EXPR _delta "0x${_word} - ${_expected}")
    if(_delta LESS -1 OR _delta GREATER 1)
      message(FATAL_ERROR "CLUT node ${index}, byte ${_pos}: expected ${_expected} +/- 1, got 0x${_word}")
    endif()
    math(EXPR _pos "${_pos} + 2")
  endforeach()
endfunction()
check_node(2 65535 56174 0 0)          # Blue
check_node(13 21196 16924 16954 27164) # Mid-gray
check_node(18 4 61219 65467 0)         # Red
