@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Run after CreateAllProfiles.bat. Stop at the first nonzero CLI status.
if not "%~2"=="" goto usage
pushd "%~dp0" || exit /b 1
if exist path.bat call .\path.bat
call :tests "%~1"
@set "status=%ERRORLEVEL%"
@echo off
popd
exit /b %status%

:tests
if "%~1"=="--coverage-formats" goto formats
if "%~1"=="--coverage-apply" goto apply
if "%~1"=="--coverage-plots" goto plots
if "%~1"=="--coverage-carriers" goto carriers
if not "%~1"=="" goto usage

where iccApplyNamedCmm || exit /b 1
where iccApplySearch || exit /b 1
where iccApplyProfiles || exit /b 1
where iccApplyToLink || exit /b 1
where iccFromCube || exit /b 1
where iccToJson || exit /b 1
where iccFromJson || exit /b 1
where iccToXml || exit /b 1
where iccFromXml || exit /b 1
where iccDumpProfile || exit /b 1
where iccPawgReport || exit /b 1
where iccTiffDump || exit /b 1
where iccSpecSepToTiff || exit /b 1
where iccProfileVisualize || exit /b 1
where iccProfileVisualizePlot || exit /b 1
where iccBenchApply || exit /b 1

@echo on

@echo Test CalcElement operations
iccApplyNamedCmm Calc\srgbCalcTest.txt 2 0 Calc\srgbCalcTest.icc 3 sRGB_v4_ICC_preference.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test extended CalcElement operations
iccApplyNamedCmm Calc\srgbCalcTest.txt 2 0 Calc\srgbCalc++Test.icc 3 sRGB_v4_ICC_preference.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test NamedColor
iccApplyNamedCmm --help
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch --help
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm Named\NamedColorTest.txt 2 0 Named\NamedColor.icc 3 -pcc PCC\Lab_float-D50_2deg.icc sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test Silver over gray (spcg) and black (spcb)
iccFromJson Named\NamedColorSilverOverGray.json Named\NamedColorSilverOverGray-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm Named\NamedColorSilverOnly.txt 0 1 Named\NamedColorSilverOverGray.icc 2000003
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm Named\NamedColorSilverOnly.txt 0 1 Named\NamedColorSilverOverGray-json.icc 1000003
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem Match the white-background spectrum among six names and read the matched name's Lab values.
iccApplyNamedCmm Named\NamedColorSilverOnly.txt 0:6 1 Named\NamedColorSilverOverGray.icc 103 Named\NamedColor.icc 103 Named\NamedColorSilverOverGray-json.icc 91
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem Resolve Silver through the Lab PCS in the opposite profile order.
iccApplyNamedCmm Named\NamedColorSilverOnly.txt 0 1 Named\NamedColorSilverOverGray-json.icc 93 Named\NamedColorSilverOverGray.icc 93
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm --table Named\NamedColorSilverOnly.txt 0 1 Named\NamedColorSilverOverGray-json.icc 93 Named\NamedColorSilverOverGray.icc 93
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile -v Named\NamedColorSilverOverGray.icc ALL
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToXml Named\NamedColorSilverOverGray-json.icc Named\generated-Silver.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson Named\NamedColorSilverOverGray.icc Named\generated-Silver.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccPawgReport --json Named\NamedColorSilverOverGray.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccPawgReport Display\GrayGSDF.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem Exercise the ICC.2 header assessment with readable non-D50 viewing conditions.
iccFromXml HDR\BT2100HlgSceneToDisplayLink.xml HDR\BT2100HlgSceneToDisplayLink.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccPawgReport --json HDR\BT2100HlgSceneToDisplayLink.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem Exercise namedColor2 XML serialization using the generated v4 profile.
iccToXml Named\NamedColorV4.icc Named\generated-NamedColorV4.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test NamedColor with D93 2degree
iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-D93_2deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test NamedColor with D93 10degree
iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-D93_10deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test NamedColor with D65 2degree
iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-D65_2deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test NamedColor with D65 10degree
iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-D65_10deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test NamedColor with D50 2degree
iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-D50_2deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test NamedColor with D50 10degree
iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-D50_10deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test NamedColor with Illuminant A 2degree
iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-IllumA_2deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test NamedColor with Illuminant A 10degree
iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-IllumA_10deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test Grayscale GSDF Display link profile with ambient luminance of 20cd/m^^2
iccDumpProfile -v 1 Display\GrayGSDF.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm Display\GrayTest.txt 3 0 -ENV:ambL 20 Display\GrayGSDF.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test RGB GSDF Display link profile with ambient luminance of 30cd/m^^2
iccApplyNamedCmm Display\RgbTest.txt 3 0 -ENV:ambL 30 Display\RgbGSDF.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test Fluorescent Color under D93
iccApplyNamedCmm Named\FluorescentNamedColorTest.txt 2 0 Named\FluorescentNamedColor.icc 3 -pcc PCC\Spec400_10_700-D93_2deg-Abs.icc SpecRef\SixChanCameraRef.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test Fluorescent Color under D65
iccApplyNamedCmm Named\FluorescentNamedColorTest.txt 2 0 Named\FluorescentNamedColor.icc 3 -pcc PCC\Spec400_10_700-D65_2deg-Abs.icc SpecRef\SixChanCameraRef.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test Fluorescent under D50, 10 degree observer
iccApplyNamedCmm Named\FluorescentNamedColorTest.txt 2 0 Named\FluorescentNamedColor.icc 3 -pcc PCC\Spec400_10_700-D50_10deg-Abs.icc SpecRef\SixChanCameraRef.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test Fluorescent under Illuminant A
iccApplyNamedCmm Named\FluorescentNamedColorTest.txt 2 0 Named\FluorescentNamedColor.icc 3 -pcc PCC\Spec400_10_700-IllumA_2deg-Abs.icc SpecRef\SixChanCameraRef.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test Sparse Matrix Named Color under D50, 2 degree observer
iccApplyNamedCmm Named\FluorescentNamedColorTest.txt 2 0 Named\SparseMatrixNamedColor.icc 3 -pcc PCC\Spec400_10_700-D50_2deg-Abs.icc SpecRef\SixChanCameraRef.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test Sparse Matrix Named Color with authored 50%% tint step under D50
iccApplyNamedCmm Named\FluorescentNamedColorTest.txt 2 0 Named\SparseMatrixNamedColorTint.icc 3 -pcc PCC\Spec400_10_700-D50_2deg-Abs.icc SpecRef\SixChanCameraRef.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test Six Channel Reflectance Camera
iccApplyNamedCmm SpecRef\sixChanTest.txt 2 0 SpecRef\SixChanCameraRef.icc 3 PCC\Spec400_10_700-D50_2deg-Abs.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test Six Channel Reflectance Camera to Lab
iccApplyNamedCmm SpecRef\sixChanTest.txt 3 0 SpecRef\SixChanCameraRef.icc 3 -pcc PCC\Spec400_10_700-D50_2deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test Six Channel Reflectance Camera reflectance under D93 to Lab
iccApplyNamedCmm SpecRef\sixChanTest.txt 3 0 SpecRef\SixChanCameraRef.icc 3 -pcc PCC\Spec400_10_700-D93_2deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test 380_5_780 Reflectance under D50 to XYZ
iccApplyNamedCmm ApplyDataFiles\cc_ref-380_5_780.txt 1 0 PCC\Spec380_5_780-D50_2deg.icc 3 PCC\XYZ_float-D50_2deg.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test 380_10_730 Reflectance under D50 to XYZ
iccApplyNamedCmm ApplyDataFiles\cc_ref-380_10_730.txt 1 0 PCC\Spec380_10_730-D50_2deg.icc 3 PCC\XYZ_float-D50_2deg.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo CalcElement based aRGB profile test
iccApplyNamedCmm -debugcalc Calc\srgbCalcTest.txt 3 0 Calc\argbCalc.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Exercise JSON conversion (content parity is not asserted here)
iccToJson sRGB_v4_ICC_preference.icc JsonCli\generated-sRGB-v4.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson JsonCli\generated-sRGB-v4.json JsonCli\generated-sRGB-v4.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Exercise authored Format JSON and XML profiles
iccFromJson Format\acs-bookends-coverage.json Format\generated-acs-bookends-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\compressed-text-coverage.json Format\generated-compressed-text-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\dict-localization-coverage.json Format\generated-dict-localization-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\format-feature-coverage.json Format\generated-format-feature-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\metadata-numeric-coverage.json Format\generated-metadata-numeric-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\response-curve-coverage.json Format\generated-response-curve-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\sequence-metadata-coverage.json Format\generated-sequence-metadata-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\acs-bookends-coverage.xml Format\generated-acs-bookends-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccPawgReport --json Format\generated-acs-bookends-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\compressed-text-coverage.xml Format\generated-compressed-text-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\dict-localization-coverage.xml Format\generated-dict-localization-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\format-feature-coverage.xml Format\generated-format-feature-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\metadata-numeric-coverage.xml Format\generated-metadata-numeric-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\response-curve-coverage.xml Format\generated-response-curve-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\sequence-metadata-coverage.xml Format\generated-sequence-metadata-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\u16fixed16-xml-precision-coverage.xml Format\generated-u16fixed16-xml-precision.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson Format\generated-acs-bookends-xml.icc Format\generated-acs-bookends-from-xml.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson Format\generated-compressed-text-xml.icc Format\generated-compressed-text-from-xml.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson Format\generated-dict-localization-xml.icc Format\generated-dict-localization-from-xml.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson Format\generated-format-feature-xml.icc Format\generated-format-feature-from-xml.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson Format\generated-metadata-numeric-xml.icc Format\generated-metadata-numeric-from-xml.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson Format\generated-response-curve-xml.icc Format\generated-response-curve-from-xml.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson Format\generated-sequence-metadata-xml.icc Format\generated-sequence-metadata-from-xml.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson Format\generated-u16fixed16-xml-precision.icc Format\generated-u16fixed16-from-xml.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToXml Format\generated-acs-bookends-json.icc Format\generated-acs-bookends-from-json.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToXml Format\generated-compressed-text-json.icc Format\generated-compressed-text-from-json.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToXml Format\generated-dict-localization-json.icc Format\generated-dict-localization-from-json.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToXml Format\generated-format-feature-json.icc Format\generated-format-feature-from-json.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToXml Format\generated-metadata-numeric-json.icc Format\generated-metadata-numeric-from-json.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToXml Format\generated-response-curve-json.icc Format\generated-response-curve-from-json.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToXml Format\generated-sequence-metadata-json.icc Format\generated-sequence-metadata-from-json.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Reimport localized text after XML and JSON conversion (#1199)
iccFromJson Format\generated-dict-localization-from-xml.json Format\generated-dict-localization-via-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\generated-dict-localization-from-json.xml Format\generated-dict-localization-via-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile -v Format\generated-dict-localization-via-json.icc desc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile Format\generated-dict-localization-via-xml.icc dct1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Check measurement flare after XML and JSON conversion (#3218)
iccFromJson Format\generated-metadata-numeric-from-xml.json Format\generated-metadata-numeric-via-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\generated-metadata-numeric-from-json.xml Format\generated-metadata-numeric-via-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile Format\generated-metadata-numeric-via-json.icc meas
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile Format\generated-metadata-numeric-via-xml.icc meas
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Exercise calculator, spectral, tone-map, and multichannel JSON elements
iccToJson Calc\srgbCalcTest.icc Format\generated-srgb-calc.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\generated-srgb-calc.json Format\generated-srgb-calc.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson Display\SpectralObserverElements.icc Format\generated-spectral-observers.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\generated-spectral-observers.json Format\generated-spectral-observers.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson HDR\BT2100HlgFullScene.icc Format\generated-hlg-scene.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\generated-hlg-scene.json Format\generated-hlg-scene.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson Overprint\17ChanPart1.icc Format\generated-17chan-overprint.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\generated-17chan-overprint.json Format\generated-17chan-overprint.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test MPE CLUT interpolation (#3225) for XML and JSON profiles
iccFromJson CLUT\nonlinear15.json CLUT\nonlinear15-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm CLUT\nonlinear15.txt 3:10:14 0 CLUT\nonlinear15.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm CLUT\nonlinear15.txt 3:10:14 1 CLUT\nonlinear15.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm CLUT\nonlinear15.txt 3:10:14 0 CLUT\nonlinear15-json.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm CLUT\nonlinear15.txt 3:10:14 1 CLUT\nonlinear15-json.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm --table CLUT\nonlinear15.txt 3:10:14 0 CLUT\nonlinear15-json.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm --table CLUT\nonlinear15.txt 3:10:14 1 CLUT\nonlinear15.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromCube CLUT\pairwise.cube CLUT\generated-pairwise.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm CLUT\nonlinear15.txt 3:10:14 0 CLUT\generated-pairwise.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm CLUT\nonlinear15.txt 3:10:14 1 CLUT\generated-pairwise.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm ApplyDataFiles\rgbFloat.txt 3:10:14 0 CLUT\generated-pairwise.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm ApplyDataFiles\rgbFloat.txt 3:10:14 1 CLUT\generated-pairwise.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Exercise standalone XML and JSON profiles missing from the coverage scripts
iccFromXml CLUT\avx2-3d-8-output.xml CLUT\generated-avx2-3d-8.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CLUT\avx2-3d-9-output.xml CLUT\generated-avx2-3d-9.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CLUT\avx2-3d-11-output.xml CLUT\generated-avx2-3d-11.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CLUT\avx2-3d-14-output.xml CLUT\generated-avx2-3d-14.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml CLUT\avx2-3d-15-output.xml CLUT\generated-avx2-3d-15.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Display\Rec2100HlgFullCC.xml Display\Rec2100HlgFullCC.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Display\Rec2100HlgFullNC.xml Display\Rec2100HlgFullNC.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomLab_int-D65_2deg.xml PCC\CustomLab_int-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObserverLab_int-D65_2deg.xml PCC\CustomObserverLab_int-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat1Lab-D50_2deg.xml PCC\CustomObservers\Cat1Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat1Lab-D65_2deg.xml PCC\CustomObservers\Cat1Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat2Lab-D50_2deg.xml PCC\CustomObservers\Cat2Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat2Lab-D65_2deg.xml PCC\CustomObservers\Cat2Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat3Lab-D50_2deg.xml PCC\CustomObservers\Cat3Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat3Lab-D65_2deg.xml PCC\CustomObservers\Cat3Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat4Lab-D50_2deg.xml PCC\CustomObservers\Cat4Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat4Lab-D65_2deg.xml PCC\CustomObservers\Cat4Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat5Lab-D50_2deg.xml PCC\CustomObservers\Cat5Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat5Lab-D65_2deg.xml PCC\CustomObservers\Cat5Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat6Lab-D50_2deg.xml PCC\CustomObservers\Cat6Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat6Lab-D65_2deg.xml PCC\CustomObservers\Cat6Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat7Lab-D50_2deg.xml PCC\CustomObservers\Cat7Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat7Lab-D65_2deg.xml PCC\CustomObservers\Cat7Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat8Lab-D50_2deg.xml PCC\CustomObservers\Cat8Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat8Lab-D65_2deg.xml PCC\CustomObservers\Cat8Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat9Lab-D50_2deg.xml PCC\CustomObservers\Cat9Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat9Lab-D65_2deg.xml PCC\CustomObservers\Cat9Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat10Lab-D50_2deg.xml PCC\CustomObservers\Cat10Lab-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Cat10Lab-D65_2deg.xml PCC\CustomObservers\Cat10Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Lab2015-D50_2deg.xml PCC\CustomObservers\Lab2015-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml PCC\CustomObservers\Lab2015-D65_2deg.xml PCC\CustomObservers\Lab2015-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Spectral\bispectral\gray-bs0004.xml Spectral\bispectral\generated-gray-bs0004.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson sRGB_v4_ICC_preference.json JsonCli\generated-sRGB-authored.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Apply generated ICC v2 profiles through their legacy transform paths
iccApplyNamedCmm Display\GrayTest.txt 3 0 V2\v2GrayTRC.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm Display\GrayTest.txt 3 0 V2\v2GrayTRCLab.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm JsonCli\cli-float.txt 3 0 V2\v2RgbLut8.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm JsonCli\cli-float.txt 3 0 V2\v2RgbMatrixTRC.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm hybrid\Data\cmykGrays.txt 3 0 V2\v2CmykLut16.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Exercise positive Spectral TIFF inspection and separation paths
@rem The four-channel MCS selector uses just the CMYK base of the six-sample TIFF.
iccApplyProfiles -threads 0 mcs\CMYKSS-Numbered-Overprint.tif mcs\generated-cmyk-preview.tif 1 0 1 0 1 mcs\Flexo-CMYKOGP\4ChanSelect-MID.icc 0 mcs\18ChanWithSpots-MVIS.icc 0 sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccTiffDump --evidence-json --list-directories Spectral\ifd\gray-subifd.tif
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccTiffDump Spectral\numeric\rgba-f16.tif
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccTiffDump Spectral\volume\rgba-lzw-predictor2-z2.tif
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccTiffDump Spectral\metadata\ycbcr-jpeg.tif
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccTiffDump --list-directories Spectral\ifd\bigtiff-multi-four-band.tif
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccTiffDump Spectral\layout\rgba-be.tif
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccTiffDump Spectral\layout\rgba-separate.tif
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccTiffDump Spectral\orientation\rgba-o6.tif
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccTiffDump Spectral\bispectral\gray-bs0004.tif Spectral\generated-gray-bs0004.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccTiffDump Spectral\rgb\rgba-u8-profiled.tif Spectral\generated-rgba.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@rem Each split needs a new destination, including after a failed run.
@set "split=%CD%\Spectral\split.%RANDOM%.%RANDOM%"
@mkdir "%split%" || exit /b 1
@pushd "%split%" || exit /b 1
@if /i not "%CD%"=="%split%" (popd & exit /b 1)
@call :split
@set "splitStatus=%ERRORLEVEL%"
@popd
@rmdir /s /q "%split%"
@if not "%splitStatus%"=="0" exit /b %splitStatus%
@if exist "%split%" exit /b 1
iccSpecSepToTiff --tiles 32 16 --bigtiff Spectral\generated-minwhite-big.tif 1 0 Spectral\gray\minwhite_ 1 1 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccSpecSepToTiff --ifd 1 Spectral\generated-subifd.tif 0 0 Spectral\ifd\gray-two-main-subifd_ 1 1 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Test iccProfileVisualize with sRGBv4_preference
iccProfileVisualize sRGB_v4_ICC_preference.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Exercise the benchmark and independent profile plot tools
iccBenchApply -suite -pixels 1024 -repeats 1 -threads 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccProfileVisualizePlot sRGB_v4_ICC_preference.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Exercise selected JSON and direct CLI cases
iccApplyNamedCmm -cfg JsonCli\case-001.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-003.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-004.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-007.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-025.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-032.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-049.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-050.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-052.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-054.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-055.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm --table -cfg JsonCli\case-055.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-059.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch -cfg JsonCli\case-066.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch -cfg JsonCli\case-067.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch -cfg JsonCli\case-068.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch -cfg JsonCli\case-069.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch -cfg JsonCli\case-070.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyProfiles -cfg JsonCli\case-071.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyProfiles -cfg JsonCli\case-072.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-080.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-081.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-083.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-084.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-087.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm -cfg JsonCli\case-088.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem Signed Lab, zero precision and declared widths narrower than the data.
iccApplyNamedCmm ApplyDataFiles\labValue.txt 3:2:1 0 Display\sRGB_D65_MAT.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem Relative sRGB to Lab differs by one 16-bit code in a* and b* (#3225, #3227).
iccApplyNamedCmm --table JsonCli\cli-16bit.txt 5:0:0 0 sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm --table JsonCli\cli-16bit.txt 5:0:0 1 sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem A calculator followed by a non-spectral three-channel profile.
iccApplyNamedCmm --table -debugcalc JsonCli\cli-16bit.txt 3 0 Calc\argbCalc.icc 1 PCC\Lab_float-D93_2deg-MAT.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch JsonCli\cli-16bit.txt 5:0:0 1 Display\sRGB_D65_MAT.icc 1 Display\sRGB_D65_MAT.icc 1 -INIT 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch --table --exportcfganddata JsonCli\generated-search.json JsonCli\cli-16bit.txt 5:0:0 1 Display\sRGB_D65_MAT.icc 1 Display\sRGB_D65_MAT.icc 1 --INIT 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch --table --cfg JsonCli\generated-search.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm --table ApplyDataFiles\labValue.txt 0 1 Named\NamedColorV4.icc 110
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm --table hybrid\Data\cmykGrays.txt 0 1 Named\NamedColorV4.icc 130
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm --table --exportcfganddata JsonCli\generated-silver.json Named\NamedColorSilverOnly.txt 0 1 Named\NamedColor.icc 1000003
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm --table --cfg JsonCli\generated-silver.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem Resample Silver over black onto the 401-channel grid (compact heading).
iccApplyNamedCmm Named\NamedColorSilverOnly.txt 3:4:1 1 Named\NamedColor.icc 1000003 PCC\Spec380_1_780-D50_2deg.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem Device channels reverse the PCS bands, so no ascending wavelength heading applies.
iccApplyNamedCmm --table Named\NamedColorSilverOnly.txt 3 1 Named\NamedColor.icc 1000003 PCC\ReverseBands.icc 3
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm JsonCli\cli-16bit.txt 5 1 Display\sRGB_D65_MAT.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch -debugcalc JsonCli\cli-float.txt 3 1 Display\sRGB_D65_MAT.icc 1 Display\sRGB_D65_MAT.icc 1 -INIT 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyProfiles -cfg JsonCli\case-105.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyProfiles JsonCli\rgb-4x4-8bit.tif JsonCli\generated-basic.tif 0 0 0 0 1 Display\sRGB_D65_MAT.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyProfiles JsonCli\rgb-4x4-8bit.tif JsonCli\generated-8to16.tif 2 0 0 0 1 Display\sRGB_D65_MAT.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyProfiles JsonCli\rgb-4x4-8bit.tif JsonCli\generated-lzw-embed.tif 1 1 0 1 1 Display\sRGB_D65_MAT.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyProfiles JsonCli\rgb-4x4-16bit.tif JsonCli\generated-16to-float.tif 3 0 0 1 1 Display\sRGB_D65_MAT.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm JsonCli\cli-float.txt 3:10 1 Display\sRGB_D65_MAT.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyNamedCmm JsonCli\cli-float.txt 3 1 Display\sRGB_D65_MAT.icc 40
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch JsonCli\cli-float.txt 3 1 Display\sRGB_D65_MAT.icc 40 Display\sRGB_D65_MAT.icc 40 -INIT 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch JsonCli\cli-float.txt 3 0 Display\sRGB_D65_MAT.icc 1 Display\sRGB_D65_MAT.icc 1 -INIT 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch --table JsonCli\cli-float.txt 3 0 Display\sRGB_D65_MAT.icc 1 Display\sRGB_D65_MAT.icc 1 -INIT 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

@echo Exercise ICC to cube, DeviceLink, and cube to ICC conversions
iccApplyToLink --help
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-sRGB-v4.cube 1 17 6 ci-code-coverage 0.0 1.0 0 1 sRGB_v4_ICC_preference.icc 2
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromCube Cube\generated-sRGB-v4.cube Cube\generated-sRGB-v4.cube.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-sRGB-v4-link.icc 0 17 0 ci-code-coverage 0.0 1.0 0 1 sRGB_v4_ICC_preference.icc 2
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-sRGB-v5-link.icc 0 17 1 ci-code-coverage 0.0 1.0 0 1 sRGB_v4_ICC_preference.icc 2
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromCube Cube\domain.cube Cube\generated-domain.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromCube Cube\input-range.cube Cube\generated-input-range.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem Samples below the float32 range round to signed zero or a subnormal.
iccFromCube Cube\underflow-samples.cube Cube\generated-underflow-samples.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem #3096: both bounds would round to zero at the requested sample precision.
iccApplyToLink Cube\generated-range.cube 1 2 0 range 0.125 0.25 0 1 sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromCube Cube\generated-range.cube Cube\generated-range.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile -v 100 Cube\generated-range.icc A2B0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-xclr-in.icc 0 2 0 input 0 1 1 1 CLUT\xclr-input.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-xclr-out.icc 0 2 0 output 0 1 1 1 CLUT\nonlinear15.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile -v Cube\generated-xclr-in.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile -v Cube\generated-xclr-out.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem C4 distinguishes Input, DeviceLink and Output. C12 exempts the link from wtpt.
iccPawgReport --json CLUT\xclr-input.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccPawgReport --json Cube\generated-xclr-in.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccPawgReport --json Issues\987\Coated_Fogra39L_VIGC_300.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem Both V4 DeviceLink tables must contain Lab, even when both endpoints use XYZ.
iccFromJson CLUT\xclr-xyz.json CLUT\xclr-xyz.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-xclr-xyz.icc 0 2 0 xyz 0 1 1 1 CLUT\xclr-xyz.icc 0 CLUT\xclr-xyz.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile -v Cube\generated-xclr-xyz.icc ALL
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem ICC.2:2023 8.6 recommends colorant information for these V5 endpoints.
iccApplyToLink Cube\generated-xclr-in-v5.icc 0 2 1 input 0 1 1 1 CLUT\xclr-input.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-xclr-out-v5.icc 0 2 1 output 0 1 1 1 CLUT\nonlinear15.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile -v Cube\generated-xclr-in-v5.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile -v Cube\generated-xclr-out-v5.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem #3225: compare every red-fastest grid node with the pairwise formula.
iccApplyToLink Cube\generated-linear.cube 1 5 6 pairwise 0 1 1 0 CLUT\generated-pairwise.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-tetra.cube 1 5 6 pairwise 0 1 1 1 CLUT\generated-pairwise.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem #3231: sample the inverse calculator through XML and a JSON round trip.
iccToJson Calc\argbCalc.icc Calc\generated-argbCalc.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Calc\generated-argbCalc.json Calc\argbCalc-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-argbCalc.cube 1 17 6 ci-code-coverage 0.0 1.0 0 1 Calc\argbCalc.icc 2
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-argbCalc-json.cube 1 17 6 ci-code-coverage 0.0 1.0 0 1 Calc\argbCalc-json.icc 2
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromCube Cube\generated-argbCalc.cube Cube\generated-argbCalc.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile -v Cube\generated-argbCalc.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@exit /b 0

:split
iccSpecSepToTiff --split ..\rgb\rgba-u8-profiled.tif rgba
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccSpecSepToTiff --split --all-ifds ..\ifd\bigtiff-multi-four-band.tif bigtiff
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccSpecSepToTiff --split --ifd-range 1:2 ..\ifd\mixed-three-ifds.tif mixed-range
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccSpecSepToTiff --split --ifd 2 ..\ifd\mixed-three-ifds.tif mixed-ifd2
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccSpecSepToTiff --split ..\volume\rgba-lzw-predictor2-z2.tif volume
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccSpecSepToTiff --photometric rgb --extra-sample unassociated-alpha ..\generated-rgba-rebuilt.tif 0 0 rgba\band_ 1 4 1 ..\generated-rgba.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccSpecSepToTiff --photometric rgb --extra-sample unassociated-alpha --tiles 16 16 --bigtiff ..\generated-volume-rebuilt.tif 1 0 volume\band_ 1 4 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@exit /b 0

rem Optional groups use a fresh copy of Testing after the default run.
:formats
@echo on
iccToXml Format\generated-spectral-observers.icc Format\generated-observer.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\generated-observer.xml Format\generated-observer.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson Named\NamedColorV4.icc Format\generated-named.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\generated-named.json Format\generated-named.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-rgb.cube 1 17 6 ci-code-coverage 0.0 1.0 1 1 sRGB_v4_ICC_preference.icc 0 sRGB_v4_ICC_preference.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromCube Cube\generated-rgb.cube Cube\generated-rgb.cube.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-rgb-v4-link.icc 0 17 0 ci-code-coverage 0.0 1.0 1 1 sRGB_v4_ICC_preference.icc 0 sRGB_v4_ICC_preference.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-rgb-v5-link.icc 0 17 1 ci-code-coverage 0.0 1.0 1 1 sRGB_v4_ICC_preference.icc 0 sRGB_v4_ICC_preference.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-env-pcc.cube 1 2 6 QA 0 1 1 1 -ENV:bkgX 0 sRGB_v4_ICC_preference.icc 1 -PCC sRGB_v4_ICC_preference.icc sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyToLink Cube\generated-wide.cube 1 20 6 ci-code-coverage -9.9e36 9.9e36 1 1 sRGB_v4_ICC_preference.icc 0 sRGB_v4_ICC_preference.icc 0
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromCube Cube\generated-wide.cube Cube\generated-wide.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToXml Cube\generated-wide.icc Format\generated-wide.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToXml Cube\generated-rgb.cube.icc Format\generated-cube.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToXml Cube\generated-rgb-v5-link.icc Format\generated-link.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\generated-link.xml Format\generated-link.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile -v 50 Format\generated-spectral-observers.icc ALL
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile -v 50 Format\generated-format-feature-json.icc ALL
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile --read --diag 100 Format\generated-sequence-metadata-json.icc ALL
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile -v 100 Format\generated-response-curve-xml.icc resp
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile 100 Format\generated-compressed-text-json.icc ALL
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccV5DspObsToV4Dsp Display\LCDDisplay.icc PCC\XYZ_float-D65_2deg-MAT.icc Format\generated-lcd-d65-v4.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccDumpProfile -v 100 Format\generated-lcd-d65-v4.icc wtpt
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccPawgReport Format\generated-lcd-d65-v4.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccRoundTrip Format\generated-lcd-d65-v4.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToJson Format\generated-lcd-d65-v4.icc Format\generated-lcd-d65-v4.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromJson Format\generated-lcd-d65-v4.json Format\generated-lcd-d65-json.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccToXml Format\generated-lcd-d65-v4.icc Format\generated-lcd-d65-v4.xml
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml Format\generated-lcd-d65-v4.xml Format\generated-lcd-d65-xml.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@exit /b 0

:apply
@echo on
@rem Search reads the RGB matrix and gray curve after profile setup (#3256).
iccApplySearch --table Display\RgbTest.txt 0:8 1 Format\generated-format-feature-xml.icc 1 Format\generated-format-feature-xml.icc 1 -INIT 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplySearch --table Display\GrayTest.txt 0:8 1 V2\v2GrayTRC.icc 1 V2\v2GrayTRC.icc 1 -INIT 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccBenchApply -pixels 257 -repeats 1 -threads 1,2 -metrics -perxform -leaf 1 sRGB_v4_ICC_preference.icc 1 V2\v2CmykLut16.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@rem Exercise the near-linear destination black point fit (#3257).
iccApplyNamedCmm JsonCli\cli-float.txt 3:10 1 sRGB_v4_ICC_preference.icc 41 V2\v2CmykLut16.icc 41
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
cd hybrid || exit /b 1
if not exist Results mkdir Results || exit /b 1
iccApplyProfiles --cfg config\rgbPageTo8Clr.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyProfiles --cfg config\grayBaseToGsdf.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyProfiles --cfg config\art1ToCmyk.json
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccApplyProfiles --quiet --threads 2 Results\art1-cmyk.tif Results\art1-srgb.tif 3 0 0 0 1 -embedded 1 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@exit /b 0

:plots
mkdir plots || exit /b 1
copy /b Named\NamedColorV4.icc plots\named.icc || exit /b 1
copy /b Named\NamedColorV4.icc plots\plot.icc || exit /b 1
copy /b sRGB_v4_ICC_preference.icc plots\srgb.icc || exit /b 1
@echo on
iccProfileVisualize plots\named.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccProfileVisualizePlot plots\plot.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccProfileVisualize -json plots\named.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccProfileVisualize -json plots\srgb.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccProfilePlot Display\sRGB_D65_MAT.icc graph chroma:xy
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@exit /b 0

:carriers
rem The release bundle and source checkout keep this input in different places.
if not exist CLI\valid-prof.heic (
  if exist .github\ci\test-data\heif\valid-prof.heic (
    copy /b .github\ci\test-data\heif\valid-prof.heic CLI\valid-prof.heic || exit /b 1
  ) else (
    copy /b ..\.github\ci\test-data\heif\valid-prof.heic CLI\valid-prof.heic || exit /b 1
  )
)
mkdir carriers\heif || exit /b 1
@echo on
iccPngDump CLI\embedded-srgb.png --write-icc sRGB_v4_ICC_preference.icc --output carriers\out.png
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccPngDump carriers\out.png carriers\png.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccJpegDump CLI\embedded-srgb.jpg --write-icc sRGB_v4_ICC_preference.icc --output carriers\out.jpg
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccJpegDump carriers\out.jpg carriers\jpg.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccHeifDump CLI\valid-prof.heic carriers\heif
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
@exit /b 0

:usage
echo Usage: RunTests.bat [--coverage-formats^|--coverage-apply^|--coverage-plots^|--coverage-carriers] 1>&2
exit /b 1
