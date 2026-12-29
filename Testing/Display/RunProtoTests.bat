@echo off
setlocal DisableDelayedExpansion
rem Copyright (C) 2024-2026 International Color Consortium.
rem SPDX-License-Identifier: BSD-3-Clause
rem See LICENSE.md for the complete license text.
pushd "%~dp0"
if not "%errorlevel%"=="0" exit /b %errorlevel%
if exist "..\path.bat" call "..\path.bat"
if not "%errorlevel%"=="0" goto :fail


echo ===========================================================================
echo Colorimetric Rec2020 profile test
iccApplyNamedCmm RgbTest.txt 3 0 Rec2020rgbColorimetric.icc 1 ..\PCC\XYZ_int-D50_2deg.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Spectral Rec2020 profile test with standard 2-degree observer
iccApplyNamedCmm RgbTest.txt 3 0 Rec2020rgbSpectral.icc 1 ..\PCC\XYZ_int-D50_2deg.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Spectral Rec2020 profile test with 20 year old 2-degree observer
iccApplyNamedCmm RgbTest.txt 3 0 Rec2020rgbSpectral.icc 1 -pcc ..\PCC\Spec400_10_700-D65_20yo2deg-MAT.icc ..\PCC\XYZ_int-D50_2deg.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Spectral Rec2020 profile test with 40 year old 2-degree observer
iccApplyNamedCmm RgbTest.txt 3 0 Rec2020rgbSpectral.icc 1 -pcc ..\PCC\Spec400_10_700-D65_40yo2deg-MAT.icc ..\PCC\XYZ_int-D50_2deg.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Spectral Rec2020 profile test with 60 year old 2-degree observer
iccApplyNamedCmm RgbTest.txt 3 0 Rec2020rgbSpectral.icc 1 -pcc ..\PCC\Spec400_10_700-D65_60yo2deg-MAT.icc ..\PCC\XYZ_int-D50_2deg.icc 1
if not "%errorlevel%"=="0" goto :fail

echo ===========================================================================
echo Spectral Rec2020 profile test with 80 year old 2-degree observer
iccApplyNamedCmm RgbTest.txt 3 0 Rec2020rgbSpectral.icc 1 -pcc ..\PCC\Spec400_10_700-D65_80yo2deg-MAT.icc ..\PCC\XYZ_int-D50_2deg.icc 1
if not "%errorlevel%"=="0" goto :fail

set "SCRIPT_STATUS=0"
goto :done

:fail
set "SCRIPT_STATUS=%errorlevel%"
if "%SCRIPT_STATUS%"=="0" set "SCRIPT_STATUS=1"

:done
popd
endlocal & exit /b %SCRIPT_STATUS%
