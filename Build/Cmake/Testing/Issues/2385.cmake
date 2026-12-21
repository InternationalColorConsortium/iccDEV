# Issue #2385 (#2379): exercise the TIFF writers changed for that issue. These
# CTests are kept for their measured ci-code-coverage gain, not as verdicts:
# the commands also pass on revisions without the fix, and the iccTiffDump
# checks that detected the defect added no coverage and were removed. Use
# iccTiffDump on the generated TIFFs to judge the stored ExtraSamples (tag 338)
# entries and libtiff diagnostics.
# SixChanInputRef maps the six-sample CMYKSS image to 36 reflectance bands;
# intent 1 selects its only transform.
set(_issue_2385_profile "${_iccdev_test_output}/issue-2385-six-chan-input-ref.icc")
iccdev_add_cli_test(iccdev.issue-2385-spectral-profile iccFromXml
  "${_iccdev_test_data}/SpecRef/SixChanInputRef.xml" "${_issue_2385_profile}")
iccdev_add_cli_test(iccdev.issue-2385-spectral-apply iccApplyProfiles
  "${_iccdev_test_data}/mcs/CMYKSS-Numbered-Overprint.tif"
  "${_iccdev_test_output}/issue-2385-spectral-36.tif"
  0 0 0 0 1 "${_issue_2385_profile}" 1)
set_tests_properties(iccdev.issue-2385-spectral-profile PROPERTIES
  REQUIRED_FILES "${_iccdev_test_data}/SpecRef/SixChanInputRef.xml"
  FIXTURES_SETUP issue-2385-profile)
set_tests_properties(iccdev.issue-2385-spectral-apply PROPERTIES
  REQUIRED_FILES "${_iccdev_test_data}/mcs/CMYKSS-Numbered-Overprint.tif"
  FIXTURES_REQUIRED issue-2385-profile)

# Both MiniTIFF writers stopped writing Predictor (317) for uncompressed data.
# Each tool writes its TIFFs beside the input profile, so each builds its own
# copy of the v2 LUT profile.
foreach(_issue_2385_tool iccProfileVisualize iccProfileVisualizePlot)
  set(_issue_2385_name "issue-2385-${_issue_2385_tool}")
  iccdev_add_cli_test(iccdev.${_issue_2385_name}-profile iccFromXml
    "${_iccdev_test_data}/V2/v2RgbLut8.xml"
    "${_iccdev_test_output}/${_issue_2385_name}.icc")
  iccdev_add_cli_test(iccdev.${_issue_2385_name} ${_issue_2385_tool}
    "${_iccdev_test_output}/${_issue_2385_name}.icc")
  set_tests_properties(iccdev.${_issue_2385_name}-profile PROPERTIES
    REQUIRED_FILES "${_iccdev_test_data}/V2/v2RgbLut8.xml"
    FIXTURES_SETUP ${_issue_2385_name}-profile)
  set_tests_properties(iccdev.${_issue_2385_name} PROPERTIES
    FIXTURES_REQUIRED ${_issue_2385_name}-profile)
endforeach()