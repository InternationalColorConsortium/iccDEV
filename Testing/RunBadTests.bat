@echo off
REM Testing/RunBadTests.bat | iccDEV Project
REM Copyright (C) 2026 The International Color Consortium.
REM All rights reserved.
REM
REM Exercise expected rejections after CreateAllProfiles.bat.
REM Each tool runs directly; preserve its raw output and native exit status.
REM Windows keeps negative C++ returns; Bash reports their low eight bits:
REM -1 = 255, -2 = 254, and -4 = 252.
setlocal EnableExtensions DisableDelayedExpansion
set "run_status=1"
set "pushed="
set "report_owned="
set "split_owned="
pushd "%~dp0" || goto :finish
set "pushed=1"
set "testing_dir=%CD%"
if exist "path.bat" call ".\path.bat"
if not "%ERRORLEVEL%"=="0" goto :fail
cd /d "%testing_dir%" || goto :fail

REM A missing input can return the same status as a rejected input.
for %%I in (
  "BadTests\collapsed-range.cube"
  "BadTests\overflow-sample.cube"
  "Calc\argbCalc.icc"
  "CalcTest\calcCheckInit.icc"
  "CLUT\nonlinear15.icc"
  "Named\NamedColorV4.icc"
  "PCC\Lab_float-D93_2deg-MAT.icc"
  "V2\v2CmykLut16.icc"
  "sRGB_v4_ICC_preference.icc"
  "BadTests\cve-2023-46602_gamt.tif"
  "BadTests\dbz-CIccCamConverter-Hyperbolic-IccCAM_cpp-Line98.icc"
  "BadTests\dbz-IccCmm_cpp-Line1466-1468.icc"
  "BadTests\hbo-CIccTagJsonChromaticity-ParseJson-IccMpeBasic_cpp-Line4572.json"
  "BadTests\hbo-CIccXformNDLut-Apply-IccCmm_cpp-Line6635.icc"
  "BadTests\hbo-CTiffImg-ReadLine-TiffImg_cpp-Line370.tiff"
  "BadTests\heap-buffer-overflow-icCurvesFromXml-IccTagXml_cpp-Line3294.xml"
  "BadTests\huaf-CIccNamedColorCmm-AddXform-IccCmm_cpp-Line10564.icc"
  "BadTests\ios-gen-p3-1x1.tif"
  "BadTests\leak-CIccSparseMatrix-Init-IccSparseMatrix_cpp-Line182.icc"
  "BadTests\leak-CIccTagDict-Read-IccTagDict_cpp-Line787.icc"
  "BadTests\leak-CIccTagJsonFactory-CreateTag-IccTagJsonFactory_cpp-Line111.icc"
  "BadTests\missing-required.icc"
  "BadTests\namedcolor2-count21.icc"
  "BadTests\npd-CIccTagSpectralDataInfo-Validate-IccTagBasic_cpp-Line11483.icc"
  "BadTests\oob-icFloatNumber-IccCmm_cpp-Line6917.icc"
  "BadTests\segv-CIccTagArray-Cleanup-IccTagComposite_cpp-Line1511.icc"
  "BadTests\snp-CIccTagJsonSparseMatrixArray-ParseJson.json"
  "BadTests\test-data-rgb-8bit.txt"
  "BadTests\test-data-rgb-float.txt"
  "BadTests\tiff-read-Rec2020rgbSpectral.icc"
  "BadTests\ub-CIccOpDefEnvVar-Exec-IccMpeCalc_cpp-Line335.icc"
  "BadTests\ub-enum-icSparseMatrixType-IccTagBasic_cpp-L4690.tiff"
  "BadTests\ub-invalid-enum-IccMpeCalc_cpp-Line3257.xml"
  "BadTests\ub-outside-range-from_json_hpp-Line356.json"
  "BadTests\ub-runtime-error-type-confusion-IccTagBasic_cpp-Line12084.xml"
  "BadTests\ub-stored-ptr-icFloatNumber-IccTagJson_cpp-Line1700.json"
  "BadTests\uio-CIccTagZipUtf8Text-Read-IccTagBasic_cpp-Line1382.icc"
  "BadTests\uio-CIccXform-Create-IccCmm_cpp-Line574.icc"
  "BadTests\uio-icUInt32Number-IccMpeCalc_cpp-Line4236.icc"
  "BadTests\uio-pos-startPos-IccMpeBasic_cpp-Line2799.icc"
  "BadTests\utf8-six-byte-invalid.icc"
  "BadTests\v4-legacy-display.icc"
  "BadTests\zero-tags.icc"
  "Display\sRGB_D65_MAT.icc"
  "Spectral\ifd\gray-then-palette.tif"
  "ApplyDataFiles\XYZValue.txt"
  "hybrid\Data\cmykGrays.txt"
  "BadTests\short-rgb.json"
  "BadTests\search-short-rgb.json"
  "BadTests\sample-index.json"
  "BadTests\sample-debug.json"
  "JsonCli\case-005.json"
  "JsonCli\case-023.json"
  "JsonCli\case-024.json"
  "JsonCli\case-025.json"
  "JsonCli\case-033.json"
  "JsonCli\case-056.json"
  "JsonCli\case-060.json"
  "JsonCli\case-064.json"
  "JsonCli\case-065.json"
  "JsonCli\case-066.json"
  "JsonCli\case-077.json"
  "JsonCli\case-079.json"
  "JsonCli\case-086.json"
) do (
  if not exist "%%~I" (
    echo Missing, unreadable, or empty input: %%~I 1>&2
    goto :fail
  )
  if %%~zI EQU 0 (
    echo Missing, unreadable, or empty input: %%~I 1>&2
    goto :fail
  )
  type "%%~I" >nul 2>&1
  if errorlevel 1 (
    echo Missing, unreadable, or empty input: %%~I 1>&2
    goto :fail
  )
)

set "report_file=%testing_dir%\BadTests\run-bad-%RANDOM%-%RANDOM%.tmp"
if exist "%report_file%" (
  echo Unexpected pre-existing report: %report_file% 1>&2
  goto :fail
)
@echo on


iccPawgReport "BadTests/uio-CIccXform-Create-IccCmm_cpp-Line574.icc"
@set "status=%ERRORLEVEL%"
@echo iccPawgReport xform exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccPawgReport "BadTests/missing-required.icc"
@set "status=%ERRORLEVEL%"
@echo iccPawgReport missing-required exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

REM The v4 display has a non-D50 white point (C1) and legacy v2 text tags (#3219).
iccPawgReport "BadTests/v4-legacy-display.icc"
@set "status=%ERRORLEVEL%"
@echo iccPawgReport v4-legacy-display exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyNamedCmm "BadTests/test-data-rgb-8bit.txt" 0 0 "BadTests/huaf-CIccNamedColorCmm-AddXform-IccCmm_cpp-Line10564.icc" 50
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm named-transform exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccFromJson "BadTests/snp-CIccTagJsonSparseMatrixArray-ParseJson.json" "BadTests/out.icc"
@set "status=%ERRORLEVEL%"
@echo iccFromJson sparse-matrix exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccDumpProfile -v 100 "BadTests/npd-CIccTagSpectralDataInfo-Validate-IccTagBasic_cpp-Line11483.icc" ALL
@set "status=%ERRORLEVEL%"
@echo iccDumpProfile spectral-info exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail

iccPawgReport "BadTests/uio-CIccTagZipUtf8Text-Read-IccTagBasic_cpp-Line1382.icc"
@set "status=%ERRORLEVEL%"
@echo iccPawgReport zip-text exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccFromJson "BadTests/hbo-CIccTagJsonChromaticity-ParseJson-IccMpeBasic_cpp-Line4572.json" "BadTests/out.icc"
@set "status=%ERRORLEVEL%"
@echo iccFromJson chromaticity exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccFromXml "BadTests/ub-runtime-error-type-confusion-IccTagBasic_cpp-Line12084.xml" "BadTests/out.icc"
@set "status=%ERRORLEVEL%"
@echo iccFromXml type-confusion exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccRoundTrip "BadTests/dbz-CIccCamConverter-Hyperbolic-IccCAM_cpp-Line98.icc"
@set "status=%ERRORLEVEL%"
@echo iccRoundTrip hyperbolic exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail

iccApplyProfiles -threads 0 "BadTests/cve-2023-46602_gamt.tif" "BadTests/out.tif" 1 0 0 0 0 "BadTests/hbo-CIccXformNDLut-Apply-IccCmm_cpp-Line6635.icc" 1
@set "status=%ERRORLEVEL%"
@echo iccApplyProfiles ND-LUT exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail

iccFromXml "BadTests/ub-invalid-enum-IccMpeCalc_cpp-Line3257.xml" "BadTests/out.icc"
@set "status=%ERRORLEVEL%"
@echo iccFromXml invalid-enum exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyNamedCmm "BadTests/test-data-rgb-float.txt" 0 0 "BadTests/oob-icFloatNumber-IccCmm_cpp-Line6917.icc" 0
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm missing-tag exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccDumpProfile -v 100 "BadTests/uio-icUInt32Number-IccMpeCalc_cpp-Line4236.icc" ALL
@set "status=%ERRORLEVEL%"
@echo iccDumpProfile calculator exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail

iccTiffDump "BadTests/ub-enum-icSparseMatrixType-IccTagBasic_cpp-L4690.tiff"
@set "status=%ERRORLEVEL%"
@echo iccTiffDump malformed-TIFF exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccPawgReport "BadTests/leak-CIccTagDict-Read-IccTagDict_cpp-Line787.icc"
@set "status=%ERRORLEVEL%"
@echo iccPawgReport dictionary exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccPawgReport "BadTests/dbz-IccCmm_cpp-Line1466-1468.icc"
@set "status=%ERRORLEVEL%"
@echo iccPawgReport CMM exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccFromXml "BadTests/heap-buffer-overflow-icCurvesFromXml-IccTagXml_cpp-Line3294.xml" "BadTests/out.icc"
@set "status=%ERRORLEVEL%"
@echo iccFromXml curves exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccRoundTrip "BadTests/uio-pos-startPos-IccMpeBasic_cpp-Line2799.icc"
@set "status=%ERRORLEVEL%"
@echo iccRoundTrip position exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail

iccApplyProfiles "BadTests/hbo-CTiffImg-ReadLine-TiffImg_cpp-Line370.tiff" "BadTests/out.tif" 0 0 0 0 1 "BadTests/tiff-read-Rec2020rgbSpectral.icc" 1
@set "status=%ERRORLEVEL%"
@echo iccApplyProfiles TIFF-read exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccPawgReport "BadTests/zero-tags.icc"
@set "status=%ERRORLEVEL%"
@echo iccPawgReport zero-tags exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyProfiles "BadTests/ios-gen-p3-1x1.tif" "BadTests/out.tif" 0 0 0 0 0 "BadTests/ub-CIccOpDefEnvVar-Exec-IccMpeCalc_cpp-Line335.icc" 0
@set "status=%ERRORLEVEL%"
@echo iccApplyProfiles environment-op exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail

iccRoundTrip "BadTests/segv-CIccTagArray-Cleanup-IccTagComposite_cpp-Line1511.icc"
@set "status=%ERRORLEVEL%"
@echo iccRoundTrip tag-array exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail

iccFromJson "BadTests/ub-outside-range-from_json_hpp-Line356.json" "BadTests/out.icc"
@set "status=%ERRORLEVEL%"
@echo iccFromJson matrix exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccFromJson "BadTests/ub-stored-ptr-icFloatNumber-IccTagJson_cpp-Line1700.json" "BadTests/out.icc"
@set "status=%ERRORLEVEL%"
@echo iccFromJson stored-pointer exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccToJson "BadTests/leak-CIccTagJsonFactory-CreateTag-IccTagJsonFactory_cpp-Line111.icc" "BadTests/out.json"
@set "status=%ERRORLEVEL%"
@echo iccToJson tag-factory exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccToXml "BadTests/leak-CIccSparseMatrix-Init-IccSparseMatrix_cpp-Line182.icc" "BadTests/out.xml"
@set "status=%ERRORLEVEL%"
@echo iccToXml sparse-matrix exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

REM This tag declares 21 named colours but encodes only 20 entries.
iccToXml "BadTests/namedcolor2-count21.icc" "BadTests/out.xml"
@set "status=%ERRORLEVEL%"
@echo iccToXml named-color count exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

REM Check the rejection reason as well as the critical-error status (#3281).
@set "report_owned=1"
iccDumpProfile -v 1 "BadTests/namedcolor2-count21.icc" > "%report_file%"
@set "status=%ERRORLEVEL%"
@type "%report_file%"
@echo iccDumpProfile named-color capacity exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail
@findstr /L /C:"ncl2 declares 21 colours and 4 device coordinates per colour." "%report_file%" >nul
@if errorlevel 1 goto :capacity_diagnostic
@findstr /L /C:"The 1004-byte tag fits at most 20 entries of 46 bytes." "%report_file%" >nul
@if errorlevel 1 goto :capacity_diagnostic

REM The unrelated copyright tag must keep the generic structural error.
@set "report_owned=1"
iccDumpProfile -v 1 "BadTests/oob-icFloatNumber-IccCmm_cpp-Line6917.icc" > "%report_file%"
@set "status=%ERRORLEVEL%"
@type "%report_file%"
@echo iccDumpProfile named-color coordinates exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail
@findstr /L /E /C:"copyrightTag - Tag has invalid structure!" "%report_file%" >nul
@if errorlevel 1 goto :coordinates_diagnostic
@findstr /L /C:"ncl2 declares 0 colours and 65536 device coordinates per colour." "%report_file%" >nul
@if errorlevel 1 goto :coordinates_diagnostic
@findstr /L /C:"The reader supports at most 256 device coordinates per colour. The profile data colour space has 3 channels." "%report_file%" >nul
@if errorlevel 1 goto :coordinates_diagnostic

REM The profile ID is valid; PAWG C1 rejects its six-byte UTF-8 sequence.
iccPawgReport "BadTests/utf8-six-byte-invalid.icc"
@set "status=%ERRORLEVEL%"
@echo iccPawgReport UTF-8 sequence exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

REM Reject the palette on the second page without publishing the grayscale first page.
@set "split_dir=%testing_dir%\Spectral\split-%RANDOM%-%RANDOM%"
@if exist "%split_dir%" goto :split_collision
@mkdir "%split_dir%" || goto :fail
@set "split_owned=1"
@cd /d "%split_dir%" || goto :fail
iccSpecSepToTiff --split --all-ifds "../ifd/gray-then-palette.tif" gray-palette
@set "status=%ERRORLEVEL%"
@echo iccSpecSepToTiff second-page palette exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail
@if exist "gray-palette" goto :split_output
@dir /a /b "gray-palette" >nul 2>&1
@if not errorlevel 1 goto :split_output
@cd /d "%testing_dir%" || goto :fail

REM Table output requires legacy stdout. Both configurations work without --table.
iccApplyNamedCmm --table --cfg "JsonCli/case-025.json"
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm table with output file exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplySearch --table --cfg "JsonCli/case-066.json"
@set "status=%ERRORLEVEL%"
@echo iccApplySearch table with JSON output exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyNamedCmm --cfg "BadTests/short-rgb.json"
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm incomplete RGB sample exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplySearch --cfg "BadTests/search-short-rgb.json"
@set "status=%ERRORLEVEL%"
@echo iccApplySearch incomplete external RGB sample exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyNamedCmm --cfg "BadTests/sample-index.json"
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm noninteger sample index exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyNamedCmm --cfg "BadTests/sample-debug.json"
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm non-array sample debug data exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

REM Reject incompatible inputs even if the channel counts agree.
iccApplySearch "hybrid/Data/cmykGrays.txt" 3 1 "Display/sRGB_D65_MAT.icc" 1 "Display/sRGB_D65_MAT.icc" 1 -INIT 1
@set "status=%ERRORLEVEL%"
@echo iccApplySearch CMYK input for RGB exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplySearch "ApplyDataFiles/XYZValue.txt" 3 1 "Display/sRGB_D65_MAT.icc" 1 "Display/sRGB_D65_MAT.icc" 1 -INIT 1
@set "status=%ERRORLEVEL%"
@echo iccApplySearch XYZ input for RGB exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

REM Expected failures from the JSON CLI exercise.
iccApplyNamedCmm -cfg "JsonCli/case-005.json"
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm 005 8-bit output exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyNamedCmm -cfg "JsonCli/case-023.json"
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm 023 legacy input exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyNamedCmm -cfg "JsonCli/case-024.json"
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm 024 IT8 input exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyNamedCmm -cfg "JsonCli/case-033.json"
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm 033 intent 41 exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyNamedCmm -cfg "JsonCli/case-056.json"
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm 056 empty profile sequence exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyNamedCmm -cfg "JsonCli/case-060.json"
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm 060 value input exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplySearch -cfg "JsonCli/case-064.json"
@set "status=%ERRORLEVEL%"
@echo iccApplySearch 064 three profiles exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail

iccApplySearch -cfg "JsonCli/case-065.json"
@set "status=%ERRORLEVEL%"
@echo iccApplySearch 065 intent 41 exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail

iccApplyNamedCmm -cfg "JsonCli/case-077.json"
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm 077 negative intent exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyNamedCmm -cfg "JsonCli/case-079.json"
@set "status=%ERRORLEVEL%"
@echo iccApplyNamedCmm 079 unknown encoding exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplySearch -cfg "JsonCli/case-086.json"
@set "status=%ERRORLEVEL%"
@echo iccApplySearch 086 mixed intents exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail

REM #3226: a thread count above the CMM limit cannot produce a measurement.
iccBenchApply -csv -pixels 32 -repeats 1 -threads 257 0 sRGB_v4_ICC_preference.icc 0
@set "status=%ERRORLEVEL%"
@echo iccBenchApply unsupported thread count exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccFromCube "BadTests/collapsed-range.cube" "BadTests/out.icc"
@set "status=%ERRORLEVEL%"
@echo iccFromCube collapsed range exit status: %status% ^(expected -2^)
@if not "%status%"=="-2" goto :fail

iccFromCube "BadTests/overflow-sample.cube" "BadTests/out.icc"
@set "status=%ERRORLEVEL%"
@echo iccFromCube overflow sample exit status: %status% ^(expected -4^)
@if not "%status%"=="-4" goto :fail

REM A rejected invocation must leave no output, even after a partial grid.
@for %%F in ("Cube\rejected-args.cube" "Cube\rejected-range.cube") do (
  @if exist "%%~F" (
    @echo Unexpected pre-existing output: %%~F 1>&2
    @goto :fail
  )
  @dir /a /b "%%~F" >nul 2>&1
  @if not errorlevel 1 (
    @echo Unexpected pre-existing output: %%~F 1>&2
    @goto :fail
  )
)

iccApplyToLink "Cube/rejected-args.cube" 1 2 6 QA 0 1 1 1
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink no profile exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail
@if exist "Cube\rejected-args.cube" goto :fail

iccApplyToLink "Cube/rejected-args.cube" 1 2 6 QA 0 1 1 1 -PCC Missing.icc sRGB_v4_ICC_preference.icc 1
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink leading PCC exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail
@if exist "Cube\rejected-args.cube" goto :fail

iccApplyToLink "Cube/rejected-args.cube" 1 2 6 QA 0 1 1 1 sRGB_v4_ICC_preference.icc 1 -PCC sRGB_v4_ICC_preference.icc -PCC Missing.icc
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink repeated PCC exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail
@if exist "Cube\rejected-args.cube" goto :fail

iccApplyToLink "Cube/rejected-args.cube" 1 2 6 QA 0 1 1 1 -ENV:abc 0 sRGB_v4_ICC_preference.icc 1
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink short ENV exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail
@if exist "Cube\rejected-args.cube" goto :fail

iccApplyToLink "Cube/rejected-args.cube" 1 2 6 QA 0 1 1 1 -ENV:abcde 0 sRGB_v4_ICC_preference.icc 1
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink long ENV exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail
@if exist "Cube\rejected-args.cube" goto :fail

REM A finite result can still exceed the Cube numeric limit.
iccApplyToLink "Cube/rejected-range.cube" 1 2 6 QA 0 2e17 1 1 "Calc/argbCalc.icc" 1
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink out-of-range cube exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail
@if exist "Cube\rejected-range.cube" goto :fail

iccApplyToLink "BadTests/out.cube" 1 2 6 trailing 0 1 0 1 sRGB_v4_ICC_preference.icc 1 -ENV:ambL 30
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink trailing ENV exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyToLink "BadTests/out.cube" 1 2 6 missing 0 1 0 1 sRGB_v4_ICC_preference.icc 1 -PCC
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink missing PCC path exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

REM Distinguish a reversed DeviceLink from a forward link after a CMYK output (#3220).
iccApplyToLink "BadTests/out.cube" 1 2 6 reverse 0 1 0 1 "CLUT/nonlinear15.icc" 0
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink reverse DeviceLink exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail

iccApplyToLink "BadTests/out.cube" 1 2 6 named 0 1 1 1 "Named/NamedColorV4.icc" 0
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink NamedColor exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail

iccApplyToLink "BadTests/out.cube" 1 2 6 mismatch 0 1 0 1 "V2/v2CmykLut16.icc" 0 "CLUT/nonlinear15.icc" 0
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink incompatible spaces exit status: %status% ^(expected -1^)
@if not "%status%"=="-1" goto :fail

REM A three-channel iccMAX nc0003 endpoint is not an ICC.1 3CLR signature.
iccApplyToLink "BadTests/nchannel.icc" 0 2 0 nc 0 1 1 1 "PCC/Lab_float-D93_2deg-MAT.icc" 0
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink V4 nc input exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

iccApplyToLink "BadTests/nchannel.icc" 0 2 0 nc 0 1 0 1 "PCC/Lab_float-D93_2deg-MAT.icc" 0
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink V4 nc output exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

REM This calculator intentionally leaves its inverse gamma input unbounded.
iccApplyToLink "BadTests/out.cube" 1 2 6 nonfinite 0 1 0 1 "CalcTest/calcCheckInit.icc" 2
@set "status=%ERRORLEVEL%"
@echo iccApplyToLink non-finite sample exit status: %status% ^(expected 1^)
@if not "%status%"=="1" goto :fail

@echo [OK] Negative CLI coverage commands returned their measured statuses.
@set "run_status=0"
@goto :finish

:capacity_diagnostic
@echo Missing named-color capacity diagnostic 1>&2
@goto :fail

:coordinates_diagnostic
@echo Unexpected copyright or named-color coordinate diagnostic 1>&2
@goto :fail

:split_collision
@echo Unexpected pre-existing split directory: %split_dir% 1>&2
@goto :fail

:split_output
@echo Expected no output at %split_dir%\gray-palette 1>&2
@goto :fail

:fail
@set "run_status=1"

:finish
@echo off
if defined pushed cd /d "%testing_dir%"
if defined report_owned if exist "%report_file%" del "%report_file%"
REM Only remove the fresh split directory when it is empty.
if defined split_owned if exist "%split_dir%\" rmdir "%split_dir%"
if defined pushed popd
endlocal & exit /b %run_status%
