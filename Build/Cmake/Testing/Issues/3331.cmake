# Issue #3331. Import the pre-#56 iccToXml spelling and export canonical XML.
if(NOT CMAKE_SCRIPT_MODE_FILE)
  set(_lab "${_iccdev_test_output}/issue-3331-lab-d65")
  add_test(NAME iccdev.issue-3331-prepare
    COMMAND "${CMAKE_COMMAND}" "-DLAB=${_lab}"
      "-DSOURCE=${_iccdev_test_data}/ICS/Lab_float-D65_2deg-Part1.xml"
      -P "${CMAKE_CURRENT_LIST_FILE}")
  set_tests_properties(iccdev.issue-3331-prepare PROPERTIES
    FIXTURES_SETUP issue-3331-input TIMEOUT 15)

  iccdev_add_cli_test(iccdev.issue-3331-from-xml iccFromXml "${_lab}-legacy.xml" "${_lab}.icc")
  set_tests_properties(iccdev.issue-3331-from-xml PROPERTIES
    FIXTURES_REQUIRED issue-3331-input FIXTURES_SETUP issue-3331-profile)
  iccdev_add_cli_test(iccdev.issue-3331-to-xml iccToXml "${_lab}.icc" "${_lab}.xml")
  set_tests_properties(iccdev.issue-3331-to-xml PROPERTIES
    FIXTURES_REQUIRED issue-3331-profile FIXTURES_SETUP issue-3331-export)

  add_test(NAME iccdev.issue-3331-lab-d65
    COMMAND "${CMAKE_COMMAND}" "-DLAB=${_lab}" -P "${CMAKE_CURRENT_LIST_FILE}")
  set_tests_properties(iccdev.issue-3331-lab-d65 PROPERTIES
    FIXTURES_REQUIRED issue-3331-export TIMEOUT 15)
  return()
endif()

set(_canonical [=[<IlluminantSPD start="380.00000000" end="780.00000000" steps="81">]=])
if(DEFINED SOURCE)
  file(READ "${SOURCE}" _xml)
  string(REPLACE "380.00000000" "380.00000000." _legacy "${_canonical}")
  string(REPLACE "${_canonical}" "${_legacy}" _input "${_xml}")
  if(_input STREQUAL _xml)
    message(FATAL_ERROR "Lab D65 fixture lacks the expected IlluminantSPD range")
  endif()
  file(REMOVE "${LAB}.icc" "${LAB}.xml")
  file(WRITE "${LAB}-legacy.xml" "${_input}")
  return()
endif()

file(READ "${LAB}.xml" _xml)
string(FIND "${_xml}" "${_canonical}" _match)
if(_match EQUAL -1)
  message(FATAL_ERROR "Lab D65 export must contain ${_canonical}")
endif()

# Locate svcn through the tag table. The observer and illuminant have
# identical ranges, so a search for the range bytes alone would be ambiguous.
file(SIZE "${LAB}.icc" _size)
file(READ "${LAB}.icc" _count OFFSET 128 LIMIT 4 HEX)
math(EXPR _end "132 + 12 * 0x${_count}")
if(_end GREATER _size)
  message(FATAL_ERROR "Truncated Lab D65 tag table")
endif()
set(_entry 132)
while(_entry LESS _end)
  file(READ "${LAB}.icc" _record OFFSET ${_entry} LIMIT 12 HEX)
  if(_record MATCHES "^7376636e") # svcn
    string(SUBSTRING "${_record}" 8 8 _offset)
    string(SUBSTRING "${_record}" 16 8 _length)
    math(EXPR _tag "0x${_offset}")
    math(EXPR _limit "${_tag} + 0x${_length}")
    break()
  endif()
  math(EXPR _entry "${_entry} + 12")
endwhile()
if(NOT DEFINED _tag OR _tag LESS _end OR _limit GREATER _size)
  message(FATAL_ERROR "Missing or out-of-bounds Lab D65 svcn tag")
endif()

# ICC.2:2023 Tables 6 and 69. Both ranges encode 380 and 780 nm as
# float16, 81 steps as uInt16, then two reserved zero bytes.
set(_range "5df0621800510000")
math(EXPR _expected "60 + 12 * 81 + 4 * 81")
file(READ "${LAB}.icc" _header OFFSET ${_tag} LIMIT 20 HEX)
if(NOT 0x${_length} EQUAL _expected OR NOT _header STREQUAL "7376636e0000000000000001${_range}")
  message(FATAL_ERROR "Unexpected svcn size 0x${_length} or observer header ${_header}")
endif()
# After the three observer vectors, skip the four temperature bytes
# between the D65 code and the illuminant range.
math(EXPR _illuminant "${_tag} + 20 + 12 * 81")
file(READ "${LAB}.icc" _d65 OFFSET ${_illuminant} LIMIT 16 HEX)
if(NOT _d65 MATCHES "^00000002........${_range}$")
  message(FATAL_ERROR "Expected D65, 380-780 nm, 81 samples and zero reserved bytes, got ${_d65}")
endif()
message(STATUS "Verified Lab D65 svcn range (380-780 nm, 81 samples) and canonical XML")
