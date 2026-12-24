# Both Gray profiles have 6f 67 after kTRC at byte 194. iccDumpProfile exits 0 for both.
# ICC.1:2001-04 6.2.2-3 leaves v2 padding values undefined.
iccdev_add_cli_test(iccdev.issue-3254-v2-padding iccDumpProfile -v Build/Cmake/Testing/Issues/3254/gray-v2-padding.icc)
set_tests_properties(iccdev.issue-3254-v2-padding PROPERTIES
  PASS_REGULAR_EXPRESSION "Profile is valid for version 2[.]40"
  FAIL_REGULAR_EXPRESSION "Warning!|NonCompliant!|Critical Error|Unable to parse")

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
