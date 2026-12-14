@echo off
setlocal
:: Auto-call path.bat if present alongside this script (for standalone bundles)
if exist "%~dp0path.bat" call "%~dp0path.bat"
set RUNTEST_STATUS=0
echo ===========================================================================
echo Test CalcElement Operations return of zero's indicates that something bad happened
call :run iccApplyNamedCmm Calc\srgbCalcTest.txt 2 0 Calc\srgbCalcTest.icc 3 sRGB_v4_ICC_preference.icc 3

echo ===========================================================================
echo Test Extended CalcElement Operations return of zero's indicates that something bad happened
call :run iccApplyNamedCmm Calc\srgbCalcTest.txt 2 0 Calc\srgbCalc++Test.icc 3 sRGB_v4_ICC_preference.icc 3


echo ===========================================================================
echo Test NamedColor
call :run iccApplyNamedCmm Named\NamedColorTest.txt 2 0 Named\NamedColor.icc 3 -pcc PCC\Lab_float-D50_2deg.icc sRGB_v4_ICC_preference.icc 1

echo ===========================================================================
echo Test NamedColor with D93 2degree
call :run iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-D93_2deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3

echo ===========================================================================
echo Test NamedColor with D93 10degree
call :run iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-D93_10deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3

echo ===========================================================================
echo Test NamedColor with D65 2degree
call :run iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-D65_2deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3

echo ===========================================================================
echo Test NamedColor with D65 10degree
call :run iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-D65_10deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3

echo ===========================================================================
echo Test NamedColor with D50 2degree
call :run iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-D50_2deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3

echo ===========================================================================
echo Test NamedColor with D50 10degree
call :run iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-D50_10deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3

echo ===========================================================================
echo Test NamedColor with Illuminant A 2degree
call :run iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-IllumA_2deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3

echo ===========================================================================
echo Test NamedColor with Illuminant A 10degree
call :run iccApplyNamedCmm Named\NamedColorTest.txt 3 0 Named\NamedColor.icc 3 -pcc PCC\Spec400_10_700-IllumA_10deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3

echo ===========================================================================
echo Test Grayscale GSDF Display link profile with ambient luminance of 20cd/m^2
call :run iccApplyNamedCmm Display\GrayTest.txt 3 0 -ENV:ambL 20 Display\GrayGSDF.icc 0

echo ===========================================================================
echo Test RGB GSDF Display link profile with ambient luminant of 30cd/m^2
call :run iccApplyNamedCmm Display\RgbTest.txt 3 0 -ENV:ambL 30 Display\RgbGSDF.icc 0

echo ===========================================================================
echo Test Fluorescent Color under D93
call :run iccApplyNamedCmm Named\FluorescentNamedColorTest.txt 2 0 Named\FluorescentNamedColor.icc 3 -pcc PCC\Spec400_10_700-D93_2deg-Abs.icc SpecRef\SixChanCameraRef.icc 1

echo ===========================================================================
echo Test Fluorescent Color under D65
call :run iccApplyNamedCmm Named\FluorescentNamedColorTest.txt 2 0 Named\FluorescentNamedColor.icc 3 -pcc PCC\Spec400_10_700-D65_2deg-Abs.icc SpecRef\SixChanCameraRef.icc 1

echo ===========================================================================
echo Test Fluorescent under D50
call :run iccApplyNamedCmm Named\FluorescentNamedColorTest.txt 2 0 Named\FluorescentNamedColor.icc 3 -pcc PCC\Spec400_10_700-D50_10deg-Abs.icc SpecRef\SixChanCameraRef.icc 1

echo ===========================================================================
echo Test Fluorescent under Illuminant A
call :run iccApplyNamedCmm Named\FluorescentNamedColorTest.txt 2 0 Named\FluorescentNamedColor.icc 3 -pcc PCC\Spec400_10_700-IllumA_2deg-Abs.icc SpecRef\SixChanCameraRef.icc 1

echo ===========================================================================
rem Same colours and the same chain as the Fluorescent cases above, but the spectral
rem PCS is a sparse matrix rather than a dense bi-spectral grid, so this drives
rem CIccPcsStepSrcSparseMatrix.  The two profiles encode the same colours, so the
rem output should track the Fluorescent output closely, allowing for the sparse
rem profile storing its matrices in quantised UInt8/UInt16 encodings.
echo Test Sparse Matrix Named Color under D50
call :run iccApplyNamedCmm Named\FluorescentNamedColorTest.txt 2 0 Named\SparseMatrixNamedColor.icc 3 -pcc PCC\Spec400_10_700-D50_2deg-Abs.icc SpecRef\SixChanCameraRef.icc 1

echo ===========================================================================
rem The same profile plus an authored 50% tint matrix, which is the midpoint of each
rem colour's tint-zero and full-tint matrices (plus one tiny off-diagonal probe entry
rem so the two matrices differ in sparsity).  Its output should match the run above at
rem every tint; the 0.5 rows are authored here and interpolated there.
echo Test Sparse Matrix Named Color with authored 50%% tint step under D50
call :run iccApplyNamedCmm Named\FluorescentNamedColorTest.txt 2 0 Named\SparseMatrixNamedColorTint.icc 3 -pcc PCC\Spec400_10_700-D50_2deg-Abs.icc SpecRef\SixChanCameraRef.icc 1

echo ===========================================================================
echo Test Six Channel Reflectance Camera
call :run iccApplyNamedCmm SpecRef\sixChanTest.txt 2 0 SpecRef\SixChanCameraRef.icc 3 PCC\Spec400_10_700-D50_2deg-Abs.icc 3

echo ===========================================================================
echo Test Six Channel Reflectance Camera to Lab
call :run iccApplyNamedCmm SpecRef\sixChanTest.txt 3 0 SpecRef\SixChanCameraRef.icc 3 -pcc PCC\Spec400_10_700-D50_2deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3

echo ===========================================================================
echo Test Six Channel Reflectance Camera reflectance under D93 to Lab
call :run iccApplyNamedCmm SpecRef\sixChanTest.txt 3 0 SpecRef\SixChanCameraRef.icc 3 -pcc PCC\Spec400_10_700-D93_2deg-Abs.icc PCC\Lab_float-D50_2deg.icc 3

echo ===========================================================================
echo Test 380_5_780 Reflectance under D50 to XYZ
call :run iccApplyNamedCmm ApplyDataFiles\cc_ref-380_5_780.txt 1 0 PCC\Spec380_5_780-D50_2deg.icc 3 PCC\XYZ_float-D50_2deg.icc 3

echo ===========================================================================
echo Test 380_10_730 Reflectance under D50 to XYZ
call :run iccApplyNamedCmm ApplyDataFiles\cc_ref-380_10_730.txt 1 0 PCC\Spec380_10_730-D50_2deg.icc 3 PCC\XYZ_float-D50_2deg.icc 3

echo ===========================================================================
echo CalcElement based aRGB profile test
call :run iccApplyNamedCmm -debugcalc Calc\srgbCalcTest.txt 3 0 Calc\argbCalc.icc 1

echo ===========================================================================
echo Test JSON round-trip (iccToJson / iccFromJson)
where iccToJson >nul 2>nul
if ERRORLEVEL 1 (
	echo iccToJson/iccFromJson not found -- skipping JSON tests
	goto after_json
)
where iccFromJson >nul 2>nul
if ERRORLEVEL 1 (
	echo iccToJson/iccFromJson not found -- skipping JSON tests
	goto after_json
)
del /q sRGB_v4_ICC_preference.json sRGB_v4_ICC_preference_rt.icc 2>nul
call :run iccToJson sRGB_v4_ICC_preference.icc sRGB_v4_ICC_preference.json
call :run iccFromJson sRGB_v4_ICC_preference.json sRGB_v4_ICC_preference_rt.icc
if exist sRGB_v4_ICC_preference_rt.icc (
	echo JSON round-trip: PASS
	del /q sRGB_v4_ICC_preference.json sRGB_v4_ICC_preference_rt.icc
) else (
	echo JSON round-trip: FAIL
	set RUNTEST_STATUS=1
)
if not exist "ColorSpace\" goto after_json
if not exist "ColorSpace\SDR\*.json" (
	echo [FAIL] ColorSpace SDR JSON fixtures are missing
	set RUNTEST_STATUS=1
	goto after_json
)
if not exist "ColorSpace\HDR\*.json" (
	echo [FAIL] ColorSpace HDR JSON fixtures are missing
	set RUNTEST_STATUS=1
	goto after_json
)
if not exist "ColorSpace\SDR\invalid\*.xml" (
	echo [FAIL] Invalid SDR XML fixtures are missing
	set RUNTEST_STATUS=1
	goto after_json
)
if not exist "ColorSpace\SDR\invalid\*.json" (
	echo [FAIL] Invalid SDR JSON fixtures are missing
	set RUNTEST_STATUS=1
	goto after_json
)
if not exist "ColorSpace\HDR\invalid\*.xml" (
	echo [FAIL] Invalid HDR XML fixtures are missing
	set RUNTEST_STATUS=1
	goto after_json
)
if not exist "ColorSpace\HDR\invalid\*.json" (
	echo [FAIL] Invalid HDR JSON fixtures are missing
	set RUNTEST_STATUS=1
	goto after_json
)
where iccFromXml >nul 2>nul
if ERRORLEVEL 1 (
	echo [FAIL] ColorSpace authored checks require iccFromXml
	set RUNTEST_STATUS=1
	goto after_json
)
where iccDumpProfile >nul 2>nul
if ERRORLEVEL 1 (
	echo [FAIL] ColorSpace authored checks require iccDumpProfile
	set RUNTEST_STATUS=1
	goto after_json
)
set "COLORSPACE_TMP=%TEMP%\iccdev-colorspace-%RANDOM%-%RANDOM%.icc"
set "COLORSPACE_DUMP=%TEMP%\iccdev-colorspace-%RANDOM%-%RANDOM%.txt"
for %%F in (ColorSpace\SDR\*.json ColorSpace\HDR\*.json) do call :check_colorspace_json "%%F"
for %%F in (ColorSpace\SDR\invalid\*.xml ColorSpace\HDR\invalid\*.xml) do call :check_invalid_colorspace "%%F" iccFromXml
for %%F in (ColorSpace\SDR\invalid\*.json ColorSpace\HDR\invalid\*.json) do call :check_invalid_colorspace "%%F" iccFromJson
del /q "%COLORSPACE_TMP%" "%COLORSPACE_DUMP%" 2>nul

:after_json
echo ===========================================================================
echo Test iccProfileVisualize with sRGBv4_preference
call :run iccProfileVisualize sRGB_v4_ICC_preference.icc

:done
exit /b %RUNTEST_STATUS%

:run
%*
if ERRORLEVEL 1 (
	echo [FAIL] Command failed: %*
	set RUNTEST_STATUS=1
)
exit /b 0

:check_colorspace_json
del /q "%COLORSPACE_TMP%" "%COLORSPACE_DUMP%" 2>nul
iccFromJson "%~1" "%COLORSPACE_TMP%" >nul 2>&1
if ERRORLEVEL 1 (
	echo [FAIL] Authored ColorSpace JSON import: %~1
	set RUNTEST_STATUS=1
	exit /b 0
)
if not exist "%COLORSPACE_TMP%" (
	echo [FAIL] Authored ColorSpace JSON wrote no ICC: %~1
	set RUNTEST_STATUS=1
	exit /b 0
)
fc /b "%COLORSPACE_TMP%" "%~dpn1.icc" >nul 2>&1
if not ERRORLEVEL 1 fc /b "%COLORSPACE_TMP%" "ColorSpace\Images\valid\%~n1.icc" >nul 2>&1
if ERRORLEVEL 1 (
	echo [FAIL] Authored ColorSpace JSON/ICC byte parity: %~1
	set RUNTEST_STATUS=1
	exit /b 0
)
iccDumpProfile -v "%COLORSPACE_TMP%" >"%COLORSPACE_DUMP%" 2>&1
if ERRORLEVEL 1 (
	echo [FAIL] Authored ColorSpace JSON dump: %~1
	set RUNTEST_STATUS=1
	exit /b 0
)
findstr /c:"Profile is valid for version" "%COLORSPACE_DUMP%" >nul
if ERRORLEVEL 1 (
	echo [FAIL] Authored ColorSpace JSON validation: %~1
	set RUNTEST_STATUS=1
) else (
	echo [OK] Authored ColorSpace JSON: %~1
)
exit /b 0

:check_invalid_colorspace
set "EXPECTED_VERDICT=Profile violates ICC specification"
set "EXPECTED_RC=0"
set "EXPECTED_DIAGNOSTIC="
if "%~n1"=="lab-pcs" set "EXPECTED_DIAGNOSTIC=HDR ColorSpace requires XYZ PCS"
if "%~n1"=="xyz-data-space" set "EXPECTED_DIAGNOSTIC=HDR ColorSpace requires RGB data"
if "%~n1"=="transfer-14-no-hagc" set "EXPECTED_DIAGNOSTIC=HDR ColorSpace TransferCharacteristics=14"
if "%~n1"=="bt2020-missing-btoa0" set "EXPECTED_DIAGNOSTIC=ColorSpace profile missing 'B2A0'"
if "%~n1"=="displayp3-missing-atob0" set "EXPECTED_DIAGNOSTIC=ColorSpace profile missing 'A2B0'"
if not defined EXPECTED_DIAGNOSTIC (
	echo [FAIL] No expected verdict for %~1
	set RUNTEST_STATUS=1
	exit /b 0
)
if /i "%~dp1"=="%CD%\ColorSpace\SDR\invalid\" (
	set "EXPECTED_VERDICT=Profile has Critical Error(s) that violate ICC specification"
	set "EXPECTED_RC=-1"
)
del /q "%COLORSPACE_TMP%" "%COLORSPACE_DUMP%" 2>nul
%~2 "%~1" "%COLORSPACE_TMP%" >nul 2>&1
if not "%ERRORLEVEL%"=="1" (
	echo [FAIL] Invalid ColorSpace converter exit %ERRORLEVEL%: %~1
	set RUNTEST_STATUS=1
	exit /b 0
)
fc /b "%COLORSPACE_TMP%" "ColorSpace\Images\invalid\%~n1.icc" >nul 2>&1
if ERRORLEVEL 1 (
	echo [FAIL] Invalid ColorSpace ICC byte parity: %~1
	set RUNTEST_STATUS=1
	exit /b 0
)
iccDumpProfile -v "%COLORSPACE_TMP%" >"%COLORSPACE_DUMP%" 2>&1
if not "%ERRORLEVEL%"=="%EXPECTED_RC%" (
	echo [FAIL] Invalid ColorSpace dump exit %ERRORLEVEL%: %~1
	set RUNTEST_STATUS=1
	exit /b 0
)
findstr /l /c:"%EXPECTED_VERDICT%" "%COLORSPACE_DUMP%" >nul
if ERRORLEVEL 1 (
	echo [FAIL] Invalid ColorSpace verdict: %~1
	set RUNTEST_STATUS=1
	exit /b 0
)
findstr /l /c:"%EXPECTED_DIAGNOSTIC%" "%COLORSPACE_DUMP%" >nul
if ERRORLEVEL 1 (
	echo [FAIL] Invalid ColorSpace diagnostic: %~1
	set RUNTEST_STATUS=1
) else (
	echo [OK] Invalid ColorSpace rejected: %~1
)
exit /b 0
