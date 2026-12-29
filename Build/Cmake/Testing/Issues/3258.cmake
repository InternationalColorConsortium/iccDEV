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

  # #3293. In reverse, this profile has distinct B2A0, B2A1 and B2A2 tables.
  set(_sat_link "${_iccdev_test_output}/issue-3293-saturation.icc")
  iccdev_add_cli_test(iccdev.issue-3293-saturation-link iccApplyToLink
    "${_sat_link}" 0 3 0 Saturation 0 1 0 1
    "${_iccdev_test_data}/Issues/987/Coated_Fogra39L_VIGC_300.icc" 2)
  set_tests_properties(iccdev.issue-3293-saturation-link PROPERTIES
    FIXTURES_SETUP fogra39-saturation)
  add_test(NAME iccdev.issue-3293-saturation-encoding
    COMMAND "${CMAKE_COMMAND}" "-DPROFILE:FILEPATH=${_sat_link}"
      -DINTENT=2 -P "${CMAKE_CURRENT_LIST_FILE}")
  iccdev_add_cli_test(iccdev.issue-3293-saturation-dump iccDumpProfile -v "${_sat_link}")
  set_tests_properties(iccdev.issue-3293-saturation-encoding iccdev.issue-3293-saturation-dump
    PROPERTIES FIXTURES_REQUIRED fogra39-saturation TIMEOUT 15)
  set_tests_properties(iccdev.issue-3293-saturation-dump PROPERTIES
    PASS_REGULAR_EXPRESSION "Rendering Intent: +Saturation.*Profile is valid for version 4[.]30"
    FAIL_REGULAR_EXPRESSION "Warning!|NonCompliant!|Error!|Unable to parse")
  return()
endif()

# ICC.1:2022 sections 7.2 and 8.6. A DeviceLink's PCS field gives its
# output colour space, and its header records the sampled rendering intent.
file(READ "${PROFILE}" _spaces OFFSET 12 LIMIT 12 HEX)
file(READ "${PROFILE}" _intent OFFSET 64 LIMIT 4 HEX)
if(INTENT EQUAL 2)
  set(_expected_spaces "6c696e6b4c616220434d594b") # linkLab CMYK
  set(_channels "0304")
  set(_dimensions "0303030000000000000000000000000002000000")
  set(_samples 108) # 3^3 x CMYK
else()
  set(_expected_spaces "6c696e6b434d594b4c616220") # linkCMYKLab
  set(_channels "0403")
  set(_dimensions "0202020200000000000000000000000002000000")
  set(_samples 48) # 2^4 x Lab
endif()
if(NOT _spaces STREQUAL _expected_spaces OR NOT _intent STREQUAL "0000000${INTENT}")
  message(FATAL_ERROR "Unexpected DeviceLink spaces ${_spaces} or intent ${_intent} for intent ${INTENT}")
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
if(NOT _header MATCHES "^6d41422000000000${_channels}0000")
  message(FATAL_ERROR "Unexpected lutAToBType or channel counts for intent ${INTENT}")
endif()
string(SUBSTRING "${_header}" 48 8 _relative)
math(EXPR _clut "${_tag} + 0x${_relative}")
math(EXPR _finish "${_clut} + 20 + ${_samples} * 2")
file(READ "${PROFILE}" _grid OFFSET ${_clut} LIMIT 20 HEX)
if(_finish GREATER _limit OR NOT _grid STREQUAL _dimensions)
  message(FATAL_ERROR "Incomplete or unexpected 16-bit CLUT geometry for intent ${INTENT}")
endif()

# ICC.1:2022 section 6.3.4.3 Table 14 maps relative paper white to
# Lab (100,0,0). Equations (4)-(6) in 6.3.2.2 map absolute white to wtpt.
# This fixture's wtpt is (55405,57464,48908)/65536. Independent D50 XYZ
# to Lab calculation gives (95.0273472628,-0.0051502013,-2.0060869706).
# Tables 12 and 13 encode v4 Lab16 with L*65535/100 and a*,b* shifted
# by 128 then multiplied by 257.
if(INTENT EQUAL 1)
  set(_expected 65535 32896 32896)
elseif(INTENT EQUAL 2)
  # Independent B2A2 calculation for the 27 Lab grid points, b* fastest.
  # Scale each axis by 65280/65535 for v2 Lab, interpolate its 4096-entry
  # input curve, tetrahedrally sample the 37^3 LUT, then interpolate the four
  # output curves. The origin alone distinguishes B2A0 and B2A1 from B2A2.
  set(_expected
    65535     7    60     0   65457    20 62547     0   57208     1 65535     0
    65152 31251    92     0   51304 44028 34941 65407    5566  5183 65523 24375
    65535 65126     0     0      14 65531 49296     0       0 65535 65535     0
    65535     0    23     0   65418    17 53621     0   59985     0 65535     0
    65142 27637    27     0   22782 17579 17437 31225    2792  2745 65503  3443
    44028 65466   131     0      86 65534   779     0       0 65535 65535     0
    65535     0     0     0   65435   100 46387     0   56307     9 65534     0
    53905 23930    83     0     489     0     0     0      19   155 65534     0
    24258 65492   350     0      10 65487    12     0       0 65452 65535     0)
elseif(INTENT EQUAL 3)
  set(_expected 62276 32895 32380)
else()
  message(FATAL_ERROR "Expected intent 1, 2 or 3")
endif()
math(EXPR _pos "${_clut} + 20")
foreach(_code IN LISTS _expected)
  file(READ "${PROFILE}" _word OFFSET ${_pos} LIMIT 2 HEX)
  math(EXPR _delta "0x${_word} - ${_code}")
  if(_delta LESS -1 OR _delta GREATER 1)
    message(FATAL_ERROR "Intent ${INTENT}, byte ${_pos}: expected ${_code} +/- 1, got 0x${_word}")
  endif()
  math(EXPR _pos "${_pos} + 2")
endforeach()
if(INTENT EQUAL 2)
  message(STATUS "Verified 27 saturation CLUT nodes (108 CMYK16 values)")
else()
  message(STATUS "Verified paper-white Lab16 for intent ${INTENT}: ${_expected}")
endif()
