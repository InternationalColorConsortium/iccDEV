@echo off
setlocal DisableDelayedExpansion
rem Testing/RunTests.bat | iccDEV Project
rem Copyright (C) 2024-2026 International Color Consortium.
rem SPDX-License-Identifier: BSD-3-Clause
rem See LICENSE.md for the complete license text.
rem Run after CreateAllProfiles.bat. Commands require zero exit status.
rem Colour values still need their independent numerical checks.

pushd "%~dp0"
if not "%errorlevel%"=="0" exit /b %errorlevel%
for %%D in (.) do set "TESTING_DIR=%%~fD"
set "SPLIT_DIR="
set "SPLIT_ACTIVE="
if exist "path.bat" call "path.bat"
if not "%errorlevel%"=="0" goto :fail
if not "%~2"=="" goto :usage
if "%~1"=="" goto :main
if "%~1"=="--coverage-formats" goto :coverage_formats
if "%~1"=="--coverage-apply" goto :coverage_apply
if "%~1"=="--coverage-plots" goto :coverage_plots
if "%~1"=="--coverage-carriers" goto :coverage_carriers
goto :usage

:coverage_formats
iccToXml Format/generated-spectral-observers.icc Format/generated-observer.xml
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/generated-observer.xml Format/generated-observer.icc
if not "%errorlevel%"=="0" goto :fail
iccToJson Named/NamedColorV4.icc Format/generated-named.json
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/generated-named.json Format/generated-named.icc
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-rgb.cube 1 17 6 ci-code-coverage 0.0 1.0 1 1 sRGB_v4_ICC_preference.icc 0 sRGB_v4_ICC_preference.icc 0
if not "%errorlevel%"=="0" goto :fail
iccFromCube Cube/generated-rgb.cube Cube/generated-rgb.cube.icc
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-rgb-v4-link.icc 0 17 0 ci-code-coverage 0.0 1.0 1 1 sRGB_v4_ICC_preference.icc 0 sRGB_v4_ICC_preference.icc 0
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-rgb-v5-link.icc 0 17 1 ci-code-coverage 0.0 1.0 1 1 sRGB_v4_ICC_preference.icc 0 sRGB_v4_ICC_preference.icc 0
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-env-pcc.cube 1 2 6 QA 0 1 1 1 -ENV:bkgX 0 sRGB_v4_ICC_preference.icc 1 -PCC sRGB_v4_ICC_preference.icc sRGB_v4_ICC_preference.icc 1
if not "%errorlevel%"=="0" goto :fail
rem Cube 1.0 bounds, but multiplying the span by index 18 first overflows float32.
iccApplyToLink Cube/generated-wide.cube 1 20 6 ci-code-coverage -9.9e36 9.9e36 1 1 sRGB_v4_ICC_preference.icc 0 sRGB_v4_ICC_preference.icc 0
if not "%errorlevel%"=="0" goto :fail
iccFromCube Cube/generated-wide.cube Cube/generated-wide.icc
if not "%errorlevel%"=="0" goto :fail
iccToXml Cube/generated-wide.icc Format/generated-wide.xml
if not "%errorlevel%"=="0" goto :fail
iccToXml Cube/generated-rgb.cube.icc Format/generated-cube.xml
if not "%errorlevel%"=="0" goto :fail
iccToXml Cube/generated-rgb-v5-link.icc Format/generated-link.xml
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/generated-link.xml Format/generated-link.icc
if not "%errorlevel%"=="0" goto :fail
rem Preserve the saturation header and Lab-to-RGB CLUT in both formats.
iccToXml Cube/generated-sRGB-v4-link.icc Format/generated-saturation.xml
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/generated-saturation.xml Format/generated-saturation-xml.icc
if not "%errorlevel%"=="0" goto :fail
iccToJson Cube/generated-sRGB-v4-link.icc Format/generated-saturation.json
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/generated-saturation.json Format/generated-saturation-json.icc
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v 50 Issues/3219/gray-input.icc meas
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v 50 Format/generated-spectral-observers.icc ALL
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v 50 Format/generated-format-feature-json.icc ALL
if not "%errorlevel%"=="0" goto :fail
rem Assess both transform directions and copy the authored optional tags.
iccRoundTrip Format/generated-format-feature-xml.icc
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile --read --diag 100 Format/generated-sequence-metadata-json.icc ALL
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v 100 Format/generated-response-curve-xml.icc resp
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile 100 Format/generated-compressed-text-json.icc ALL
if not "%errorlevel%"=="0" goto :fail
iccV5DspObsToV4Dsp Display/LCDDisplay.icc PCC/XYZ_float-D65_2deg-MAT.icc Format/generated-lcd-d65-v4.icc
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v 100 Format/generated-lcd-d65-v4.icc wtpt
if not "%errorlevel%"=="0" goto :fail
iccPawgReport Format/generated-lcd-d65-v4.icc
if not "%errorlevel%"=="0" goto :fail
iccRoundTrip Format/generated-lcd-d65-v4.icc
if not "%errorlevel%"=="0" goto :fail
iccToJson Format/generated-lcd-d65-v4.icc Format/generated-lcd-d65-v4.json
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/generated-lcd-d65-v4.json Format/generated-lcd-d65-json.icc
if not "%errorlevel%"=="0" goto :fail
iccToXml Format/generated-lcd-d65-v4.icc Format/generated-lcd-d65-v4.xml
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/generated-lcd-d65-v4.xml Format/generated-lcd-d65-xml.icc
if not "%errorlevel%"=="0" goto :fail
goto :success

:coverage_apply
rem Search reads the RGB matrix and gray curve after profile setup (#3256).
iccApplySearch --table Display/RgbTest.txt 0:8 1 Format/generated-format-feature-xml.icc 1 Format/generated-format-feature-xml.icc 1 -INIT 1
if not "%errorlevel%"=="0" goto :fail
iccApplySearch --table Display/GrayTest.txt 0:8 1 V2/v2GrayTRC.icc 1 V2/v2GrayTRC.icc 1 -INIT 1
if not "%errorlevel%"=="0" goto :fail
rem 257 activates two workers and gives the first one the extra pixel.
iccBenchApply -pixels 257 -repeats 1 -threads 1,2 -metrics -perxform -leaf 1 sRGB_v4_ICC_preference.icc 1 V2/v2CmykLut16.icc 1
if not "%errorlevel%"=="0" goto :fail
rem Exercise the near-linear destination black point fit (#3257).
iccApplyNamedCmm JsonCli/cli-float.txt 3:10 1 sRGB_v4_ICC_preference.icc 41 V2/v2CmykLut16.icc 41
if not "%errorlevel%"=="0" goto :fail
rem The input prefers relative (1). The output prefers perceptual (0),
rem but an automatic output stage uses the preceding input intent.
iccApplyNamedCmm --table --cfg JsonCli/automatic-intent.json
if not "%errorlevel%"=="0" goto :fail
iccApplyProfiles --cfg JsonCli/automatic-intent.json
if not "%errorlevel%"=="0" goto :fail
iccApplyProfiles JsonCli/rgb-4x4-8bit.tif JsonCli/generated-relative.tif 1 0 0 0 1 ApplyDataFiles/test-profiles/sRGB_D65_MAT.icc 1 sRGB_v4_ICC_preference.icc 1
if not "%errorlevel%"=="0" goto :fail
rem Resolve the sRGB reference by rfnm and apply the local overrides (ICC.2 8.7, #1993).
cd /d Encoding
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm ../JsonCli/cli-16bit.txt 3 1 sRgbEncodingOverrides.icc 1 ../sRGB_v4_ICC_preference.icc 1
if not "%errorlevel%"=="0" goto :fail
cd /d ../hybrid
if not "%errorlevel%"=="0" goto :fail
if not exist Results mkdir Results
if not "%errorlevel%"=="0" goto :fail
iccApplyProfiles --cfg config/rgbPageTo8Clr.json
if not "%errorlevel%"=="0" goto :fail
iccApplyProfiles --cfg config/grayBaseToGsdf.json
if not "%errorlevel%"=="0" goto :fail
iccApplyProfiles --cfg config/art1ToCmyk.json
if not "%errorlevel%"=="0" goto :fail
iccApplyProfiles --quiet --threads 2 Results/art1-cmyk.tif Results/art1-srgb.tif 3 0 0 0 1 -embedded 1 ../sRGB_v4_ICC_preference.icc 1
if not "%errorlevel%"=="0" goto :fail
goto :success

:coverage_plots
mkdir plots
if not "%errorlevel%"=="0" goto :fail
copy /y Named\NamedColorV4.icc plots\named.icc
if not "%errorlevel%"=="0" goto :fail
copy /y Named\NamedColorV4.icc plots\plot.icc
if not "%errorlevel%"=="0" goto :fail
copy /y sRGB_v4_ICC_preference.icc plots\srgb.icc
if not "%errorlevel%"=="0" goto :fail
iccProfileVisualize plots/named.icc
if not "%errorlevel%"=="0" goto :fail
iccProfileVisualizePlot plots/plot.icc
if not "%errorlevel%"=="0" goto :fail
iccProfileVisualize -json plots/named.icc
if not "%errorlevel%"=="0" goto :fail
iccProfileVisualize -json plots/srgb.icc
if not "%errorlevel%"=="0" goto :fail
iccProfilePlot Display/sRGB_D65_MAT.icc graph chroma:xy
if not "%errorlevel%"=="0" goto :fail
goto :success

:coverage_carriers
mkdir carriers carriers\heif
if not "%errorlevel%"=="0" goto :fail
iccPngDump CLI/embedded-srgb.png --write-icc sRGB_v4_ICC_preference.icc --output carriers/out.png
if not "%errorlevel%"=="0" goto :fail
iccPngDump carriers/out.png carriers/png.icc
if not "%errorlevel%"=="0" goto :fail
iccJpegDump CLI/embedded-srgb.jpg --write-icc sRGB_v4_ICC_preference.icc --output carriers/out.jpg
if not "%errorlevel%"=="0" goto :fail
iccJpegDump carriers/out.jpg carriers/jpg.icc
if not "%errorlevel%"=="0" goto :fail
set "HEIF_INPUT=CLI\valid-prof.heic"
if not exist "%HEIF_INPUT%" set "HEIF_INPUT=.github\ci\test-data\heif\valid-prof.heic"
if not exist "%HEIF_INPUT%" set "HEIF_INPUT=..\.github\ci\test-data\heif\valid-prof.heic"
iccHeifDump "%HEIF_INPUT%" carriers/heif
if not "%errorlevel%"=="0" goto :fail
goto :success

:main

echo ====================== Entering Testing/RunTests.bat ==========================
where iccApplyNamedCmm
if not "%errorlevel%"=="0" goto :fail
where iccApplySearch
if not "%errorlevel%"=="0" goto :fail
where iccApplyProfiles
if not "%errorlevel%"=="0" goto :fail
where iccApplyToLink
if not "%errorlevel%"=="0" goto :fail
where iccFromCube
if not "%errorlevel%"=="0" goto :fail
where iccToJson
if not "%errorlevel%"=="0" goto :fail
where iccFromJson
if not "%errorlevel%"=="0" goto :fail
where iccToXml
if not "%errorlevel%"=="0" goto :fail
where iccFromXml
if not "%errorlevel%"=="0" goto :fail
where iccDumpProfile
if not "%errorlevel%"=="0" goto :fail
where iccPawgReport
if not "%errorlevel%"=="0" goto :fail
where iccTiffDump
if not "%errorlevel%"=="0" goto :fail
where iccSpecSepToTiff
if not "%errorlevel%"=="0" goto :fail
where iccProfileVisualize
if not "%errorlevel%"=="0" goto :fail
where iccProfileVisualizePlot
if not "%errorlevel%"=="0" goto :fail
where iccBenchApply
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test CalcElement Operations return of zero's indicates that something bad happened
iccApplyNamedCmm Calc/srgbCalcTest.txt 2 0 Calc/srgbCalcTest.icc 3 sRGB_v4_ICC_preference.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test Extended CalcElement Operations return of zero's indicates that something bad happened
iccApplyNamedCmm Calc/srgbCalcTest.txt 2 0 Calc/srgbCalc++Test.icc 3 sRGB_v4_ICC_preference.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test NamedColor
iccApplyNamedCmm --help
if not "%errorlevel%"=="0" goto :fail
iccApplySearch --help
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm Named/NamedColorTest.txt 2 0 Named/NamedColor.icc 3 -pcc PCC/Lab_float-D50_2deg.icc sRGB_v4_ICC_preference.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test Silver over gray (spcg) and black (spcb)
iccFromJson Named/NamedColorSilverOverGray.json Named/NamedColorSilverOverGray-json.icc
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm Named/NamedColorSilverOnly.txt 0 1 Named/NamedColorSilverOverGray.icc 2000003
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm Named/NamedColorSilverOnly.txt 0 1 Named/NamedColorSilverOverGray-json.icc 1000003
if not "%errorlevel%"=="0" goto :fail
rem Match the white-background spectrum among six names and read the matched name's Lab values.
iccApplyNamedCmm Named/NamedColorSilverOnly.txt 0:6 1 Named/NamedColorSilverOverGray.icc 103 Named/NamedColor.icc 103 Named/NamedColorSilverOverGray-json.icc 91
if not "%errorlevel%"=="0" goto :fail
rem Resolve Silver through the Lab PCS in the opposite profile order.
iccApplyNamedCmm Named/NamedColorSilverOnly.txt 0 1 Named/NamedColorSilverOverGray-json.icc 93 Named/NamedColorSilverOverGray.icc 93
if not "%errorlevel%"=="0" goto :fail
@echo on
iccApplyNamedCmm --table Named/NamedColorSilverOnly.txt 0 1 Named/NamedColorSilverOverGray-json.icc 93 Named/NamedColorSilverOverGray.icc 93
if not "%errorlevel%"=="0" goto :fail
@echo off
iccDumpProfile -v Named/NamedColorSilverOverGray.icc ALL
if not "%errorlevel%"=="0" goto :fail
iccToXml Named/NamedColorSilverOverGray-json.icc Named/generated-Silver.xml
if not "%errorlevel%"=="0" goto :fail
iccToJson Named/NamedColorSilverOverGray.icc Named/generated-Silver.json
if not "%errorlevel%"=="0" goto :fail
iccPawgReport --json Named/NamedColorSilverOverGray.icc
if not "%errorlevel%"=="0" goto :fail
iccPawgReport Display/GrayGSDF.icc
if not "%errorlevel%"=="0" goto :fail
rem Exercise the ICC.2 header assessment with readable non-D50 viewing conditions.
iccFromXml HDR/BT2100HlgSceneToDisplayLink.xml HDR/BT2100HlgSceneToDisplayLink.icc
if not "%errorlevel%"=="0" goto :fail
iccPawgReport --json HDR/BT2100HlgSceneToDisplayLink.icc
if not "%errorlevel%"=="0" goto :fail

rem Synthetic profiles for the ColorSync cases in #3219. The Spanish and
rem Portuguese dscm records share a string. C1 also reports the negative red Z.
iccDumpProfile -v 1 Issues/3219/dscm-input.icc dscm
if not "%errorlevel%"=="0" goto :fail
iccPawgReport Issues/3219/dscm-input.icc
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v 1 Issues/3219/gray-input.icc
if not "%errorlevel%"=="0" goto :fail
iccPawgReport Issues/3219/xyz-threshold.icc
if not "%errorlevel%"=="0" goto :fail
iccPawgReport Issues/3219/rgb-gamut.icc
if not "%errorlevel%"=="0" goto :fail

rem Assess and serialize the generated v4 namedColor2 profile.
iccPawgReport Named/NamedColorV4.icc
if not "%errorlevel%"=="0" goto :fail
iccToXml Named/NamedColorV4.icc Named/generated-NamedColorV4.xml
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test NamedColor with D93 2degree
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D93_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test NamedColor with D93 10degree
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D93_10deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test NamedColor with D65 2degree
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D65_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test NamedColor with D65 10degree
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D65_10deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test NamedColor with D50 2degree
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D50_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test NamedColor with D50 10degree
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D50_10deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test NamedColor with Illuminant A 2degree
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-IllumA_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test NamedColor with Illuminant A 10degree
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-IllumA_10deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test Grayscale GSDF Display link profile with ambient luminance of 20cd/m^^2
iccDumpProfile -v 1 Display/GrayGSDF.icc
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm Display/GrayTest.txt 3 0 -ENV:ambL 20 Display/GrayGSDF.icc 0
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test RGB GSDF Display link profile with ambient luminant of 30cd/m^^2
iccApplyNamedCmm Display/RgbTest.txt 3 0 -ENV:ambL 30 Display/RgbGSDF.icc 0
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test Fluorescent Color under D93
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/FluorescentNamedColor.icc 3 -pcc PCC/Spec400_10_700-D93_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test Fluorescent Color under D65
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/FluorescentNamedColor.icc 3 -pcc PCC/Spec400_10_700-D65_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test Fluorescent under D50
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/FluorescentNamedColor.icc 3 -pcc PCC/Spec400_10_700-D50_10deg-Abs.icc SpecRef/SixChanCameraRef.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test Fluorescent under Illuminant A
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/FluorescentNamedColor.icc 3 -pcc PCC/Spec400_10_700-IllumA_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
rem Same colours and the same chain as the Fluorescent cases above, but the spectral PCS
rem is a sparse matrix rather than a dense bi-spectral grid, so this drives
rem CIccPcsStepSrcSparseMatrix.  The two profiles encode the same colours, so the output
rem should track the Fluorescent output closely, allowing for the sparse profile storing
rem its matrices in quantised UInt8/UInt16 encodings.
echo Test Sparse Matrix Named Color under D50
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/SparseMatrixNamedColor.icc 3 -pcc PCC/Spec400_10_700-D50_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
rem The same profile plus an authored 50%% tint matrix, which is the midpoint of each
rem colour's tint-zero and full-tint matrices (plus one tiny off-diagonal probe entry so
rem the two matrices differ in sparsity).  Its output should match the run above at every
rem tint; the 0.5 rows are the interesting ones, authored here and interpolated there.
echo Test Sparse Matrix Named Color with authored 50%% tint step under D50
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/SparseMatrixNamedColorTint.icc 3 -pcc PCC/Spec400_10_700-D50_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test Six Channel Reflectance Camera
iccApplyNamedCmm SpecRef/sixChanTest.txt 2 0 SpecRef/SixChanCameraRef.icc 3 PCC/Spec400_10_700-D50_2deg-Abs.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test Six Channel Reflectance Camera to Lab
iccApplyNamedCmm SpecRef/sixChanTest.txt 3 0 SpecRef/SixChanCameraRef.icc 3 -pcc PCC/Spec400_10_700-D50_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test Six Channel Reflectance Camera reflectance under D93 to Lab
iccApplyNamedCmm SpecRef/sixChanTest.txt 3 0 SpecRef/SixChanCameraRef.icc 3 -pcc PCC/Spec400_10_700-D93_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test 380_5_780 Reflectance under D50 to XYZ
iccApplyNamedCmm ApplyDataFiles/cc_ref-380_5_780.txt 1 0 PCC/Spec380_5_780-D50_2deg.icc 3 PCC/XYZ_float-D50_2deg.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test 380_10_730 Reflectance under D50 to XYZ
iccApplyNamedCmm ApplyDataFiles/cc_ref-380_10_730.txt 1 0 PCC/Spec380_10_730-D50_2deg.icc 3 PCC/XYZ_float-D50_2deg.icc 3
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo CalcElement based aRGB profile test
iccApplyNamedCmm -debugcalc Calc/srgbCalcTest.txt 3 0 Calc/argbCalc.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Exercise JSON conversion (content parity is not asserted here)
iccToJson sRGB_v4_ICC_preference.icc JsonCli/generated-sRGB-v4.json
if not "%errorlevel%"=="0" goto :fail
iccFromJson JsonCli/generated-sRGB-v4.json JsonCli/generated-sRGB-v4.icc
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Exercise authored Format JSON and XML profiles
iccFromJson Format/acs-bookends-coverage.json Format/generated-acs-bookends-json.icc
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/compressed-text-coverage.json Format/generated-compressed-text-json.icc
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/dict-localization-coverage.json Format/generated-dict-localization-json.icc
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/format-feature-coverage.json Format/generated-format-feature-json.icc
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/metadata-numeric-coverage.json Format/generated-metadata-numeric-json.icc
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/response-curve-coverage.json Format/generated-response-curve-json.icc
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/sequence-metadata-coverage.json Format/generated-sequence-metadata-json.icc
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/u16fixed16-xml-precision-coverage.json Format/generated-u16fixed16-json.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/acs-bookends-coverage.xml Format/generated-acs-bookends-xml.icc
if not "%errorlevel%"=="0" goto :fail
iccPawgReport --json Format/generated-acs-bookends-xml.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/compressed-text-coverage.xml Format/generated-compressed-text-xml.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/dict-localization-coverage.xml Format/generated-dict-localization-xml.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/format-feature-coverage.xml Format/generated-format-feature-xml.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/metadata-numeric-coverage.xml Format/generated-metadata-numeric-xml.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/response-curve-coverage.xml Format/generated-response-curve-xml.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/sequence-metadata-coverage.xml Format/generated-sequence-metadata-xml.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/u16fixed16-xml-precision-coverage.xml Format/generated-u16fixed16-xml-precision.icc
if not "%errorlevel%"=="0" goto :fail
iccToJson Format/generated-acs-bookends-xml.icc Format/generated-acs-bookends-from-xml.json
if not "%errorlevel%"=="0" goto :fail
iccToJson Format/generated-compressed-text-xml.icc Format/generated-compressed-text-from-xml.json
if not "%errorlevel%"=="0" goto :fail
iccToJson Format/generated-dict-localization-xml.icc Format/generated-dict-localization-from-xml.json
if not "%errorlevel%"=="0" goto :fail
iccToJson Format/generated-format-feature-xml.icc Format/generated-format-feature-from-xml.json
if not "%errorlevel%"=="0" goto :fail
iccToJson Format/generated-metadata-numeric-xml.icc Format/generated-metadata-numeric-from-xml.json
if not "%errorlevel%"=="0" goto :fail
iccToJson Format/generated-response-curve-xml.icc Format/generated-response-curve-from-xml.json
if not "%errorlevel%"=="0" goto :fail
iccToJson Format/generated-sequence-metadata-xml.icc Format/generated-sequence-metadata-from-xml.json
if not "%errorlevel%"=="0" goto :fail
iccToJson Format/generated-u16fixed16-xml-precision.icc Format/generated-u16fixed16-from-xml.json
if not "%errorlevel%"=="0" goto :fail
iccToXml Format/generated-acs-bookends-json.icc Format/generated-acs-bookends-from-json.xml
if not "%errorlevel%"=="0" goto :fail
iccToXml Format/generated-compressed-text-json.icc Format/generated-compressed-text-from-json.xml
if not "%errorlevel%"=="0" goto :fail
iccToXml Format/generated-dict-localization-json.icc Format/generated-dict-localization-from-json.xml
if not "%errorlevel%"=="0" goto :fail
iccToXml Format/generated-format-feature-json.icc Format/generated-format-feature-from-json.xml
if not "%errorlevel%"=="0" goto :fail
iccToXml Format/generated-metadata-numeric-json.icc Format/generated-metadata-numeric-from-json.xml
if not "%errorlevel%"=="0" goto :fail
iccToXml Format/generated-response-curve-json.icc Format/generated-response-curve-from-json.xml
if not "%errorlevel%"=="0" goto :fail
iccToXml Format/generated-sequence-metadata-json.icc Format/generated-sequence-metadata-from-json.xml
if not "%errorlevel%"=="0" goto :fail
iccToXml Format/generated-u16fixed16-json.icc Format/generated-u16fixed16-from-json.xml
if not "%errorlevel%"=="0" goto :fail

rem Both uf32 arrays must preserve the first nonzero step and the maximum word.
iccFromXml Format/generated-u16fixed16-from-json.xml Format/generated-u16fixed16-via-xml.icc
if not "%errorlevel%"=="0" goto :fail
fc /b Format\generated-u16fixed16-xml-precision.icc Format\generated-u16fixed16-json.icc
if not "%errorlevel%"=="0" goto :fail
fc /b Format\generated-u16fixed16-xml-precision.icc Format\generated-u16fixed16-via-xml.icc
if not "%errorlevel%"=="0" goto :fail

echo Reimport localized text after XML and JSON conversion (#1199)
iccFromJson Format/generated-dict-localization-from-xml.json Format/generated-dict-localization-via-json.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/generated-dict-localization-from-json.xml Format/generated-dict-localization-via-xml.icc
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v Format/generated-dict-localization-via-json.icc desc
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile Format/generated-dict-localization-via-xml.icc dct1
if not "%errorlevel%"=="0" goto :fail

echo Check measurement flare after XML and JSON conversion (#3218)
iccFromJson Format/generated-metadata-numeric-from-xml.json Format/generated-metadata-numeric-via-json.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml Format/generated-metadata-numeric-from-json.xml Format/generated-metadata-numeric-via-xml.icc
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile Format/generated-metadata-numeric-via-json.icc meas
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile Format/generated-metadata-numeric-via-xml.icc meas
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Exercise calculator, spectral, tone-map, and multichannel JSON elements
iccToJson Calc/srgbCalcTest.icc Format/generated-srgb-calc.json
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/generated-srgb-calc.json Format/generated-srgb-calc.icc
if not "%errorlevel%"=="0" goto :fail
iccToJson Display/SpectralObserverElements.icc Format/generated-spectral-observers.json
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/generated-spectral-observers.json Format/generated-spectral-observers.icc
if not "%errorlevel%"=="0" goto :fail
iccToJson HDR/BT2100HlgFullScene.icc Format/generated-hlg-scene.json
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/generated-hlg-scene.json Format/generated-hlg-scene.icc
if not "%errorlevel%"=="0" goto :fail
iccToJson Overprint/17ChanPart1.icc Format/generated-17chan-overprint.json
if not "%errorlevel%"=="0" goto :fail
iccFromJson Format/generated-17chan-overprint.json Format/generated-17chan-overprint.icc
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test MPE CLUT interpolation (#3225) for XML and JSON profiles
iccFromJson CLUT/nonlinear15.json CLUT/nonlinear15-json.icc
if not "%errorlevel%"=="0" goto :fail
@echo on
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 0 CLUT/nonlinear15.icc 0
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 1 CLUT/nonlinear15.icc 0
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 0 CLUT/nonlinear15-json.icc 0
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 1 CLUT/nonlinear15-json.icc 0
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm --table CLUT/nonlinear15.txt 3:10:14 0 CLUT/nonlinear15-json.icc 0
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm --table CLUT/nonlinear15.txt 3:10:14 1 CLUT/nonlinear15.icc 0
if not "%errorlevel%"=="0" goto :fail
iccFromCube CLUT/pairwise.cube CLUT/generated-pairwise.icc
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 0 CLUT/generated-pairwise.icc 0
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 1 CLUT/generated-pairwise.icc 0
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm ApplyDataFiles/rgbFloat.txt 3:10:14 0 CLUT/generated-pairwise.icc 0
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm ApplyDataFiles/rgbFloat.txt 3:10:14 1 CLUT/generated-pairwise.icc 0
if not "%errorlevel%"=="0" goto :fail
@echo off

echo ===========================================================================
echo Exercise standalone XML and JSON profiles missing from the coverage scripts
iccFromXml CLUT/avx2-3d-8-output.xml CLUT/generated-avx2-3d-8.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml CLUT/avx2-3d-9-output.xml CLUT/generated-avx2-3d-9.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml CLUT/avx2-3d-11-output.xml CLUT/generated-avx2-3d-11.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml CLUT/avx2-3d-14-output.xml CLUT/generated-avx2-3d-14.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml CLUT/avx2-3d-15-output.xml CLUT/generated-avx2-3d-15.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml Display/Rec2100HlgFullCC.xml Display/Rec2100HlgFullCC.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml Display/Rec2100HlgFullNC.xml Display/Rec2100HlgFullNC.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomLab_int-D65_2deg.xml PCC/CustomLab_int-D65_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObserverLab_int-D65_2deg.xml PCC/CustomObserverLab_int-D65_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat1Lab-D50_2deg.xml PCC/CustomObservers/Cat1Lab-D50_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat1Lab-D65_2deg.xml PCC/CustomObservers/Cat1Lab-D65_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat2Lab-D50_2deg.xml PCC/CustomObservers/Cat2Lab-D50_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat2Lab-D65_2deg.xml PCC/CustomObservers/Cat2Lab-D65_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat3Lab-D50_2deg.xml PCC/CustomObservers/Cat3Lab-D50_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat3Lab-D65_2deg.xml PCC/CustomObservers/Cat3Lab-D65_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat4Lab-D50_2deg.xml PCC/CustomObservers/Cat4Lab-D50_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat4Lab-D65_2deg.xml PCC/CustomObservers/Cat4Lab-D65_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat5Lab-D50_2deg.xml PCC/CustomObservers/Cat5Lab-D50_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat5Lab-D65_2deg.xml PCC/CustomObservers/Cat5Lab-D65_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat6Lab-D50_2deg.xml PCC/CustomObservers/Cat6Lab-D50_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat6Lab-D65_2deg.xml PCC/CustomObservers/Cat6Lab-D65_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat7Lab-D50_2deg.xml PCC/CustomObservers/Cat7Lab-D50_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat7Lab-D65_2deg.xml PCC/CustomObservers/Cat7Lab-D65_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat8Lab-D50_2deg.xml PCC/CustomObservers/Cat8Lab-D50_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat8Lab-D65_2deg.xml PCC/CustomObservers/Cat8Lab-D65_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat9Lab-D50_2deg.xml PCC/CustomObservers/Cat9Lab-D50_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat9Lab-D65_2deg.xml PCC/CustomObservers/Cat9Lab-D65_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat10Lab-D50_2deg.xml PCC/CustomObservers/Cat10Lab-D50_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Cat10Lab-D65_2deg.xml PCC/CustomObservers/Cat10Lab-D65_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Lab2015-D50_2deg.xml PCC/CustomObservers/Lab2015-D50_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml PCC/CustomObservers/Lab2015-D65_2deg.xml PCC/CustomObservers/Lab2015-D65_2deg.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml Spectral/bispectral/gray-bs0004.xml Spectral/bispectral/generated-gray-bs0004.icc
if not "%errorlevel%"=="0" goto :fail
iccFromJson sRGB_v4_ICC_preference.json JsonCli/generated-sRGB-authored.icc
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Apply generated ICC v2 profiles through their legacy transform paths
iccApplyNamedCmm Display/GrayTest.txt 3 0 V2/v2GrayTRC.icc 1
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm Display/GrayTest.txt 3 0 V2/v2GrayTRCLab.icc 1
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm JsonCli/cli-float.txt 3 0 V2/v2RgbLut8.icc 1
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm JsonCli/cli-float.txt 3 0 V2/v2RgbMatrixTRC.icc 1
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm hybrid/Data/cmykGrays.txt 3 0 V2/v2CmykLut16.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Exercise positive Spectral TIFF inspection and separation paths
rem The four-channel MCS selector uses just the CMYK base of the six-sample TIFF.
iccApplyProfiles -threads 0 mcs/CMYKSS-Numbered-Overprint.tif mcs/generated-cmyk-preview.tif 1 0 1 0 1 mcs/Flexo-CMYKOGP/4ChanSelect-MID.icc 0 mcs/18ChanWithSpots-MVIS.icc 0 sRGB_v4_ICC_preference.icc 1
if not "%errorlevel%"=="0" goto :fail
iccTiffDump --evidence-json --list-directories Spectral/ifd/gray-subifd.tif
if not "%errorlevel%"=="0" goto :fail
iccTiffDump Spectral/numeric/rgba-f16.tif
if not "%errorlevel%"=="0" goto :fail
iccTiffDump Spectral/volume/rgba-lzw-predictor2-z2.tif
if not "%errorlevel%"=="0" goto :fail
iccTiffDump Spectral/metadata/ycbcr-jpeg.tif
if not "%errorlevel%"=="0" goto :fail
iccTiffDump --list-directories Spectral/ifd/bigtiff-multi-four-band.tif
if not "%errorlevel%"=="0" goto :fail
iccTiffDump Spectral/layout/rgba-be.tif
if not "%errorlevel%"=="0" goto :fail
iccTiffDump Spectral/layout/rgba-separate.tif
if not "%errorlevel%"=="0" goto :fail
iccTiffDump Spectral/orientation/rgba-o6.tif
if not "%errorlevel%"=="0" goto :fail
iccTiffDump Spectral/bispectral/gray-bs0004.tif Spectral/generated-gray-bs0004.icc
if not "%errorlevel%"=="0" goto :fail
iccTiffDump Spectral/rgb/rgba-u8-profiled.tif Spectral/generated-rgba.icc
if not "%errorlevel%"=="0" goto :fail
rem Split requires new destinations, even when retrying after a partial run.
:choose_split
set "SPLIT_DIR=%TESTING_DIR%\Spectral\split.%RANDOM%.%RANDOM%"
if exist "%SPLIT_DIR%" goto :choose_split
mkdir "%SPLIT_DIR%"
if not "%errorlevel%"=="0" goto :fail
pushd "%SPLIT_DIR%"
if not "%errorlevel%"=="0" goto :fail
set "SPLIT_ACTIVE=1"
iccSpecSepToTiff --split ../rgb/rgba-u8-profiled.tif rgba
if not "%errorlevel%"=="0" goto :fail
iccSpecSepToTiff --split --all-ifds ../ifd/bigtiff-multi-four-band.tif bigtiff
if not "%errorlevel%"=="0" goto :fail
iccSpecSepToTiff --split --ifd-range 1:2 ../ifd/mixed-three-ifds.tif mixed-range
if not "%errorlevel%"=="0" goto :fail
iccSpecSepToTiff --split --ifd 2 ../ifd/mixed-three-ifds.tif mixed-ifd2
if not "%errorlevel%"=="0" goto :fail
iccSpecSepToTiff --split ../volume/rgba-lzw-predictor2-z2.tif volume
if not "%errorlevel%"=="0" goto :fail
iccSpecSepToTiff --photometric rgb --extra-sample unassociated-alpha ../generated-rgba-rebuilt.tif 0 0 rgba/band_ 1 4 1 ../generated-rgba.icc
if not "%errorlevel%"=="0" goto :fail
iccSpecSepToTiff --photometric rgb --extra-sample unassociated-alpha --tiles 16 16 --bigtiff ../generated-volume-rebuilt.tif 1 0 volume/band_ 1 4 1
if not "%errorlevel%"=="0" goto :fail
popd
if not "%errorlevel%"=="0" goto :fail
set "SPLIT_ACTIVE="
iccSpecSepToTiff --tiles 32 16 --bigtiff Spectral/generated-minwhite-big.tif 1 0 Spectral/gray/minwhite_ 1 1 1
if not "%errorlevel%"=="0" goto :fail
iccSpecSepToTiff --ifd 1 Spectral/generated-subifd.tif 0 0 Spectral/ifd/gray-two-main-subifd_ 1 1 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Test iccProfileVisualize with sRGBv4_preference
iccProfileVisualize sRGB_v4_ICC_preference.icc
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Exercise the benchmark and independent profile plot tools
iccBenchApply -suite -pixels 1024 -repeats 1 -threads 1
if not "%errorlevel%"=="0" goto :fail
iccProfileVisualizePlot sRGB_v4_ICC_preference.icc
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Exercise selected JSON and direct CLI cases
rem Inputs are in JsonCli; generated profiles come from CreateAllProfiles.sh.
rem 001: encoding=value
iccApplyNamedCmm -cfg JsonCli/case-001.json
if not "%errorlevel%"=="0" goto :fail
rem 003: encoding=unitFloat
iccApplyNamedCmm -cfg JsonCli/case-003.json
if not "%errorlevel%"=="0" goto :fail
rem 004: encoding=percent
iccApplyNamedCmm -cfg JsonCli/case-004.json
if not "%errorlevel%"=="0" goto :fail
rem 007: encoding=16BitV2
iccApplyNamedCmm -cfg JsonCli/case-007.json
if not "%errorlevel%"=="0" goto :fail
rem 025: write color data to a file
iccApplyNamedCmm -cfg JsonCli/case-025.json
if not "%errorlevel%"=="0" goto :fail
rem 032: intent=3
iccApplyNamedCmm -cfg JsonCli/case-032.json
if not "%errorlevel%"=="0" goto :fail
rem 049: iccEnvVars
iccApplyNamedCmm -cfg JsonCli/case-049.json
if not "%errorlevel%"=="0" goto :fail
rem 050: pccEnvVars
iccApplyNamedCmm -cfg JsonCli/case-050.json
if not "%errorlevel%"=="0" goto :fail
rem 052: pccFile=sRGB
iccApplyNamedCmm -cfg JsonCli/case-052.json
if not "%errorlevel%"=="0" goto :fail
rem 054: 2-profile chain
iccApplyNamedCmm -cfg JsonCli/case-054.json
if not "%errorlevel%"=="0" goto :fail
rem 055: mixed intent and interpolation, with one request per profile
@echo on
iccApplyNamedCmm -cfg JsonCli/case-055.json
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm --table -cfg JsonCli/case-055.json
if not "%errorlevel%"=="0" goto :fail
@echo off
rem 059: colorData.encoding=16Bit
iccApplyNamedCmm -cfg JsonCli/case-059.json
if not "%errorlevel%"=="0" goto :fail
rem 066: search: adjustPcsLuminance=true
iccApplySearch -cfg JsonCli/case-066.json
if not "%errorlevel%"=="0" goto :fail
rem 067: search: useV5SubProfile=true
iccApplySearch -cfg JsonCli/case-067.json
if not "%errorlevel%"=="0" goto :fail
rem 068: search: initial.interpolation
iccApplySearch -cfg JsonCli/case-068.json
if not "%errorlevel%"=="0" goto :fail
rem 069: search: pccWeights with weight=1.0
iccApplySearch -cfg JsonCli/case-069.json
if not "%errorlevel%"=="0" goto :fail
rem 070: search: 8Bit encoding
iccApplySearch -cfg JsonCli/case-070.json
if not "%errorlevel%"=="0" goto :fail
rem 071 and 072: TIFF output encoding from JSON
iccApplyProfiles -cfg JsonCli/case-071.json
if not "%errorlevel%"=="0" goto :fail
iccApplyProfiles -cfg JsonCli/case-072.json
if not "%errorlevel%"=="0" goto :fail
rem 080: inline float input and output
iccApplyNamedCmm -cfg JsonCli/case-080.json
if not "%errorlevel%"=="0" goto :fail
rem 081: empty data array
iccApplyNamedCmm -cfg JsonCli/case-081.json
if not "%errorlevel%"=="0" goto :fail
rem 083: all fields set
iccApplyNamedCmm -cfg JsonCli/case-083.json
if not "%errorlevel%"=="0" goto :fail
rem 084: all booleans true
iccApplyNamedCmm -cfg JsonCli/case-084.json
if not "%errorlevel%"=="0" goto :fail
@echo on
rem 087: srcFile=legacy external
iccApplyNamedCmm -cfg JsonCli/case-087.json
if not "%errorlevel%"=="0" goto :fail
rem 088: srcFile=json external
iccApplyNamedCmm -cfg JsonCli/case-088.json
if not "%errorlevel%"=="0" goto :fail
rem Signed Lab, zero precision and declared widths narrower than the data.
iccApplyNamedCmm ApplyDataFiles/labValue.txt 3:2:1 0 Display/sRGB_D65_MAT.icc 1
if not "%errorlevel%"=="0" goto :fail
rem Relative sRGB to Lab differs by one 16-bit code in a* and b* (#3225, #3227).
iccApplyNamedCmm --table JsonCli/cli-16bit.txt 5:0:0 0 sRGB_v4_ICC_preference.icc 1
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm --table JsonCli/cli-16bit.txt 5:0:0 1 sRGB_v4_ICC_preference.icc 1
if not "%errorlevel%"=="0" goto :fail
rem A calculator followed by a non-spectral three-channel profile.
iccApplyNamedCmm --table -debugcalc JsonCli/cli-16bit.txt 3 0 Calc/argbCalc.icc 1 PCC/Lab_float-D93_2deg-MAT.icc 3
if not "%errorlevel%"=="0" goto :fail
iccApplySearch JsonCli/cli-16bit.txt 5:0:0 1 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 -INIT 1
if not "%errorlevel%"=="0" goto :fail
iccApplySearch --table --exportcfganddata JsonCli/generated-search.json JsonCli/cli-16bit.txt 5:0:0 1 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 --INIT 1
if not "%errorlevel%"=="0" goto :fail
iccApplySearch --table --cfg JsonCli/generated-search.json
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm --table ApplyDataFiles/labValue.txt 0 1 Named/NamedColorV4.icc 110
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm --table hybrid/Data/cmykGrays.txt 0 1 Named/NamedColorV4.icc 130
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm --table --exportcfganddata JsonCli/generated-silver.json Named/NamedColorSilverOnly.txt 0 1 Named/NamedColor.icc 1000003
if not "%errorlevel%"=="0" goto :fail
iccApplyNamedCmm --table --cfg JsonCli/generated-silver.json
if not "%errorlevel%"=="0" goto :fail
rem Resample Silver over black onto the 401-channel grid (compact heading).
iccApplyNamedCmm Named/NamedColorSilverOnly.txt 3:4:1 1 Named/NamedColor.icc 1000003 PCC/Spec380_1_780-D50_2deg.icc 3
if not "%errorlevel%"=="0" goto :fail
rem Device channels reverse the PCS bands, so no ascending wavelength heading applies.
iccApplyNamedCmm --table Named/NamedColorSilverOnly.txt 3 1 Named/NamedColor.icc 1000003 PCC/ReverseBands.icc 3
if not "%errorlevel%"=="0" goto :fail
rem 091: cli: 16Bit enc(5)
iccApplyNamedCmm JsonCli/cli-16bit.txt 5 1 Display/sRGB_D65_MAT.icc 1
if not "%errorlevel%"=="0" goto :fail
@echo off
rem 097: search cli: -debugcalc
iccApplySearch -debugcalc JsonCli/cli-float.txt 3 1 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 -INIT 1
if not "%errorlevel%"=="0" goto :fail
rem 105: applyProfiles: 2-profile chain real TIFF
iccApplyProfiles -cfg JsonCli/case-105.json
if not "%errorlevel%"=="0" goto :fail
rem 108: profiles cli: basic same-enc
iccApplyProfiles JsonCli/rgb-4x4-8bit.tif JsonCli/generated-basic.tif 0 0 0 0 1 Display/sRGB_D65_MAT.icc 1
if not "%errorlevel%"=="0" goto :fail
rem 110: profiles cli: 16-bit enc(2)
iccApplyProfiles JsonCli/rgb-4x4-8bit.tif JsonCli/generated-8to16.tif 2 0 0 0 1 Display/sRGB_D65_MAT.icc 1
if not "%errorlevel%"=="0" goto :fail
rem 112: profiles cli: LZW(1)+embed(1)
iccApplyProfiles JsonCli/rgb-4x4-8bit.tif JsonCli/generated-lzw-embed.tif 1 1 0 1 1 Display/sRGB_D65_MAT.icc 1
if not "%errorlevel%"=="0" goto :fail
rem 114: profiles cli: 16src->float+embed
iccApplyProfiles JsonCli/rgb-4x4-16bit.tif JsonCli/generated-16to-float.tif 3 0 0 1 1 Display/sRGB_D65_MAT.icc 1
if not "%errorlevel%"=="0" goto :fail
@echo on
rem 119: cli named: float enc(3) prec(10)
iccApplyNamedCmm JsonCli/cli-float.txt 3:10 1 Display/sRGB_D65_MAT.icc 1
if not "%errorlevel%"=="0" goto :fail
rem 120: cli named: BPC intent(40)
iccApplyNamedCmm JsonCli/cli-float.txt 3 1 Display/sRGB_D65_MAT.icc 40
if not "%errorlevel%"=="0" goto :fail
rem 124: search cli: BPC intent(40)
iccApplySearch JsonCli/cli-float.txt 3 1 Display/sRGB_D65_MAT.icc 40 Display/sRGB_D65_MAT.icc 40 -INIT 0
if not "%errorlevel%"=="0" goto :fail
rem 125: search cli: linear interp(0)
iccApplySearch JsonCli/cli-float.txt 3 0 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 -INIT 1
if not "%errorlevel%"=="0" goto :fail
iccApplySearch --table JsonCli/cli-float.txt 3 0 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 -INIT 1
if not "%errorlevel%"=="0" goto :fail
@echo off
echo [OK] Selected JSON CLI cases

echo ===========================================================================
echo Exercise ICC to cube, DeviceLink, and cube to ICC conversions
@echo on
iccApplyToLink --help
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-sRGB-v4.cube 1 17 6 ci-code-coverage 0.0 1.0 0 1 sRGB_v4_ICC_preference.icc 2
if not "%errorlevel%"=="0" goto :fail
iccFromCube Cube/generated-sRGB-v4.cube Cube/generated-sRGB-v4.cube.icc
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-sRGB-v4-link.icc 0 17 0 ci-code-coverage 0.0 1.0 0 1 sRGB_v4_ICC_preference.icc 2
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-sRGB-v5-link.icc 0 17 1 ci-code-coverage 0.0 1.0 0 1 sRGB_v4_ICC_preference.icc 2
if not "%errorlevel%"=="0" goto :fail
iccFromCube Cube/domain.cube Cube/generated-domain.icc
if not "%errorlevel%"=="0" goto :fail
iccFromCube Cube/input-range.cube Cube/generated-input-range.icc
if not "%errorlevel%"=="0" goto :fail
rem Samples below the float32 range round to signed zero or a subnormal.
iccFromCube Cube/underflow-samples.cube Cube/generated-underflow-samples.icc
if not "%errorlevel%"=="0" goto :fail
rem #3096: both bounds would round to zero at the requested sample precision.
iccApplyToLink Cube/generated-range.cube 1 2 0 range 0.125 0.25 0 1 sRGB_v4_ICC_preference.icc 1
if not "%errorlevel%"=="0" goto :fail
iccFromCube Cube/generated-range.cube Cube/generated-range.icc
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v 100 Cube/generated-range.icc A2B0
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-xclr-in.icc 0 2 0 input 0 1 1 1 CLUT/xclr-input.icc 0
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-xclr-out.icc 0 2 0 output 0 1 1 1 CLUT/nonlinear15.icc 0
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v Cube/generated-xclr-in.icc
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v Cube/generated-xclr-out.icc
if not "%errorlevel%"=="0" goto :fail
rem C4 distinguishes Input, DeviceLink and Output. C12 exempts the link from wtpt.
iccPawgReport --json CLUT/xclr-input.icc
if not "%errorlevel%"=="0" goto :fail
iccPawgReport --json Cube/generated-xclr-in.icc
if not "%errorlevel%"=="0" goto :fail
iccPawgReport --json Issues/987/Coated_Fogra39L_VIGC_300.icc
if not "%errorlevel%"=="0" goto :fail
rem Both V4 DeviceLink tables must contain Lab, even when both endpoints use XYZ.
iccFromJson CLUT/xclr-xyz.json CLUT/xclr-xyz.icc
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-xclr-xyz.icc 0 2 0 xyz 0 1 1 1 CLUT/xclr-xyz.icc 0 CLUT/xclr-xyz.icc 0
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v Cube/generated-xclr-xyz.icc ALL
if not "%errorlevel%"=="0" goto :fail
rem ICC.2:2023 8.6 recommends colorant information for these V5 endpoints.
iccApplyToLink Cube/generated-xclr-in-v5.icc 0 2 1 input 0 1 1 1 CLUT/xclr-input.icc 0
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-xclr-out-v5.icc 0 2 1 output 0 1 1 1 CLUT/nonlinear15.icc 0
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v Cube/generated-xclr-in-v5.icc
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v Cube/generated-xclr-out-v5.icc
if not "%errorlevel%"=="0" goto :fail
rem #3225: compare every red-fastest grid node with the pairwise formula.
iccApplyToLink Cube/generated-linear.cube 1 5 6 pairwise 0 1 1 0 CLUT/generated-pairwise.icc 0
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-tetra.cube 1 5 6 pairwise 0 1 1 1 CLUT/generated-pairwise.icc 0
if not "%errorlevel%"=="0" goto :fail
rem #3231: sample the inverse calculator through XML and a JSON round trip.
iccToJson Calc/argbCalc.icc Calc/generated-argbCalc.json
if not "%errorlevel%"=="0" goto :fail
iccFromJson Calc/generated-argbCalc.json Calc/argbCalc-json.icc
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-argbCalc.cube 1 17 6 ci-code-coverage 0.0 1.0 0 1 Calc/argbCalc.icc 2
if not "%errorlevel%"=="0" goto :fail
iccApplyToLink Cube/generated-argbCalc-json.cube 1 17 6 ci-code-coverage 0.0 1.0 0 1 Calc/argbCalc-json.icc 2
if not "%errorlevel%"=="0" goto :fail
iccFromCube Cube/generated-argbCalc.cube Cube/generated-argbCalc.icc
if not "%errorlevel%"=="0" goto :fail
iccDumpProfile -v Cube/generated-argbCalc.icc
if not "%errorlevel%"=="0" goto :fail
@echo off
echo [OK] Cube and DeviceLink conversions

echo ====================== Exiting Testing/RunTests.bat ==========================
goto :success

:usage
echo Usage RunTests.bat [--coverage-formats^|--coverage-apply^|--coverage-plots^|--coverage-carriers] 1>&2
set "RUNTEST_STATUS=2"
goto :cleanup

:fail
set "RUNTEST_STATUS=%errorlevel%"
if "%RUNTEST_STATUS%"=="0" set "RUNTEST_STATUS=1"
goto :cleanup

:success
set "RUNTEST_STATUS=0"

:cleanup
if defined SPLIT_ACTIVE popd
if not defined SPLIT_DIR goto :return
rem Resolve the parent before removing this run's private split directory.
for %%D in ("%SPLIT_DIR%\..") do if /i not "%%~fD"=="%TESTING_DIR%\Spectral" goto :cleanup_error
if exist "%SPLIT_DIR%\" rmdir /s /q "%SPLIT_DIR%"
if not "%errorlevel%"=="0" goto :cleanup_error
goto :return

:cleanup_error
echo Unable to clean the private spectral split directory. 1>&2
if "%RUNTEST_STATUS%"=="0" set "RUNTEST_STATUS=1"

:return
popd
endlocal & exit /b %RUNTEST_STATUS%
