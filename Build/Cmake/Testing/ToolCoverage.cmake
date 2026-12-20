# One direct CLI invocation per tool. These small examples exercise tracked
# fixtures and show where maintainers can add measured command-line coverage.
iccdev_add_cli_test(iccdev.tool-dump-profile iccDumpProfile
  -v 1 "${_iccdev_test_data}/sRGB_v4_ICC_preference.icc")
iccdev_add_cli_test(iccdev.tool-to-xml iccToXml
  "${_iccdev_test_data}/sRGB_v4_ICC_preference.icc" "${_iccdev_test_output}/srgb.xml")
iccdev_add_cli_test(iccdev.tool-from-xml iccFromXml
  "${_iccdev_test_data}/Format/format-feature-coverage.xml" "${_iccdev_test_output}/format-xml.icc")
iccdev_add_cli_test(iccdev.tool-to-json iccToJson
  "${_iccdev_test_data}/sRGB_v4_ICC_preference.icc" "${_iccdev_test_output}/srgb.json")
iccdev_add_cli_test(iccdev.tool-from-json iccFromJson
  "${_iccdev_test_data}/Format/metadata-numeric-coverage.json" "${_iccdev_test_output}/format-json.icc")
iccdev_add_cli_test(iccdev.tool-png-dump iccPngDump
  "${_iccdev_test_data}/CLI/embedded-srgb.png")
iccdev_add_cli_test(iccdev.tool-jpeg-dump iccJpegDump
  "${_iccdev_test_data}/CLI/embedded-srgb.jpg")
iccdev_add_cli_test(iccdev.tool-tiff-dump iccTiffDump
  "${_iccdev_test_data}/ApplyDataFiles/seed-tiff-none-rgb-8x8.tif")
iccdev_add_cli_test(iccdev.tool-pawg-report iccPawgReport
  "${_iccdev_test_data}/sRGB_v4_ICC_preference.icc")
iccdev_add_cli_test(iccdev.tool-round-trip iccRoundTrip
  "${_iccdev_test_data}/sRGB_v4_ICC_preference.icc")
iccdev_add_cli_test(iccdev.tool-profile-plot iccProfilePlot
  "${_iccdev_test_data}/sRGB_v4_ICC_preference.icc" list)
