# Copyright (c) 2026 International Color Consortium.
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE.md for the complete license text.
#
# Issue #3258. The first CMYK grid node is unprinted paper white.
if(NOT CMAKE_SCRIPT_MODE_FILE)
  foreach(_intent IN ITEMS 1 3)
    set(_white_link "${_iccdev_test_output}/issue-3258-white-${_intent}.icc")
    iccdev_add_cli_test(iccdev.issue-3258-white-${_intent}-link iccApplyToLink
      "${_white_link}" 0 2 0 PaperWhite 0 1 1 1
      "${_iccdev_test_data}/Issues/987/Coated_Fogra39L_VIGC_300.icc" ${_intent})
    set_tests_properties(iccdev.issue-3258-white-${_intent}-link PROPERTIES
      FIXTURES_SETUP white-${_intent})
    add_test(NAME iccdev.issue-3258-white-${_intent}-encoding
      COMMAND "${CMAKE_COMMAND}" "-DPROFILE:FILEPATH=${_white_link}"
        "-DINTENT=${_intent}" -P "${CMAKE_CURRENT_LIST_FILE}")
    set_tests_properties(iccdev.issue-3258-white-${_intent}-encoding PROPERTIES
      FIXTURES_REQUIRED white-${_intent} TIMEOUT 15)
  endforeach()
  return()
endif()

# ICC.1:2022 sections 7.2 and 8.6. A DeviceLink's PCS field gives its
# output colour space, and its header records the sampled rendering intent.
file(READ "${PROFILE}" _spaces OFFSET 12 LIMIT 12 HEX)
file(READ "${PROFILE}" _intent OFFSET 64 LIMIT 4 HEX)
if(NOT _spaces STREQUAL "6c696e6b434d594b4c616220" OR
   NOT _intent STREQUAL "0000000${INTENT}")
  message(FATAL_ERROR "Expected a CMYK to Lab DeviceLink with intent ${INTENT}")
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

# ICC.1:2022 Tables 45 and 46. Follow the tag-relative mAB CLUT offset.
file(READ "${PROFILE}" _header OFFSET ${_tag} LIMIT 32 HEX)
if(NOT _header MATCHES "^6d4142200000000004030000")
  message(FATAL_ERROR "Expected a four-input, three-output lutAToBType")
endif()
string(SUBSTRING "${_header}" 48 8 _relative)
math(EXPR _clut "${_tag} + 0x${_relative}")
math(EXPR _finish "${_clut} + 20 + 16 * 3 * 2")
file(READ "${PROFILE}" _grid OFFSET ${_clut} LIMIT 20 HEX)
if(_finish GREATER _limit OR NOT _grid STREQUAL "0202020200000000000000000000000002000000")
  message(FATAL_ERROR "Expected a complete 2x2x2x2 CLUT with two-byte Lab samples")
endif()

# ICC.1:2022 section 6.3.4.3 Table 14 maps relative paper white to
# Lab (100,0,0). Equations (4)-(6) in 6.3.2.2 map absolute white to wtpt.
# This fixture's wtpt is (55405,57464,48908)/65536. Independent D50 XYZ
# to Lab calculation gives (95.0273472628,-0.0051502013,-2.0060869706).
# Tables 12 and 13 encode v4 Lab16 with L*65535/100 and a*,b* shifted
# by 128 then multiplied by 257.
if(INTENT EQUAL 1)
  set(_expected 65535 32896 32896)
elseif(INTENT EQUAL 3)
  set(_expected 62276 32895 32380)
else()
  message(FATAL_ERROR "Expected relative intent 1 or absolute intent 3")
endif()
math(EXPR _pos "${_clut} + 20")
foreach(_code IN LISTS _expected)
  file(READ "${PROFILE}" _word OFFSET ${_pos} LIMIT 2 HEX)
  math(EXPR _delta "0x${_word} - ${_code}")
  if(_delta LESS -1 OR _delta GREATER 1)
    message(FATAL_ERROR "Paper white, byte ${_pos}: expected ${_code} +/- 1, got 0x${_word}")
  endif()
  math(EXPR _pos "${_pos} + 2")
endforeach()
message(STATUS "Verified paper-white Lab16 for intent ${INTENT}: ${_expected}")
