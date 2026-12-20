# Issue #987: the attached 8,652,444-byte FOGRA39 profile must load through
# ReadIccProfile. The reported failure read the 'chad' tag type 'sf32'
# (1936077618) as a tag size. Without -v, iccDumpProfile exits 1 on a parse
# failure (#2453). Also reject the diagnostic and the misread value.
# --diag takes no value, so the following 1 is the dump verbosity.
# The fixture came from github.com/user-attachments/files/27490581 and matches
# registry.color.org/profile-registry/Coated_Fogra39L_VIGC_300, whose terms
# allow sharing but require VIGC's written permission to alter or sell it.
# SHA-256:
# 6df43849a84d2632e7900a125f657bd09364ed56775bc4740c1e39a5492d47e3.
iccdev_add_cli_test(iccdev.issue-987-read-profile iccDumpProfile
  --read --diag 1 "${_iccdev_test_data}/Issues/987/Coated_Fogra39L_VIGC_300.icc")
set_tests_properties(iccdev.issue-987-read-profile PROPERTIES
  REQUIRED_FILES "${_iccdev_test_data}/Issues/987/Coated_Fogra39L_VIGC_300.icc"
  FAIL_REGULAR_EXPRESSION "Unable to parse|1936077618")
