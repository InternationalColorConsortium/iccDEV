@REM ###############################################################################
@REM Testing/hybrid/SpectralImageReproduction.bat | iccDEV Project
@REM Copyright (C) 2024-2026 The International Color Consortium.
@REM                                        All rights reserved.
@REM
@REM Reproduce the FULL 600x420 multispectral cows image into the hybrid CMYK
@REM printer profile by spectral inverse search, under the same four observing
@REM conditions (D93 / Illuminant A / D50 / F11) the cmykGrays search uses.
@REM
@REM Deliberately NOT part of BuildAndTest.bat: every pixel runs a Nelder-Mead
@REM search across four weighted PCCs, so the full image costs minutes rather
@REM than the seconds the 92x64 icon step costs.  Run BuildAndTest.bat first --
@REM it builds ICC/ and produces Results/MS_smCows.tif, the input consumed here.
@REM ###############################################################################

@setlocal EnableExtensions DisableDelayedExpansion
@set "script_pushed="
@pushd "%~dp0"
@if not "%ERRORLEVEL%"=="0" goto :fail
@set "script_pushed=1"
@set "TOOLDIR="
@if exist "..\iccApplyProfiles.exe" set "TOOLDIR=..\"

@if not exist "Results\MS_smCows.tif" (
  @echo missing Results\MS_smCows.tif -- run BuildAndTest.bat first
  @goto :fail
)
@if not exist "ICC\CMYK_Hybrid_Profile.icc" (
  @echo missing ICC\CMYK_Hybrid_Profile.icc -- run BuildAndTest.bat first
  @goto :fail
)
@if not exist "ICC\Lab_float-D50_2deg.icc" (
  @echo missing ICC\Lab_float-D50_2deg.icc -- run BuildAndTest.bat first
  @goto :fail
)
@if not exist "ICC\Lab_float-D93_2deg-MAT.icc" (
  @echo missing ICC\Lab_float-D93_2deg-MAT.icc -- run BuildAndTest.bat first
  @goto :fail
)
@if not exist "ICC\Lab_float-F11_2deg-MAT.icc" (
  @echo missing ICC\Lab_float-F11_2deg-MAT.icc -- run BuildAndTest.bat first
  @goto :fail
)
@if not exist "ICC\Lab_float-IllumA_2deg-MAT.icc" (
  @echo missing ICC\Lab_float-IllumA_2deg-MAT.icc -- run BuildAndTest.bat first
  @goto :fail
)

@ECHO *****************************************************************
@ECHO Spectral image reproduction: full MS cows to hybrid CMYK by inverse search
@ECHO This runs an inverse search per pixel; expect minutes, not seconds.
@ECHO *****************************************************************

"%TOOLDIR%iccApplyProfiles" -threads 0 -cfg config/msCowsToCmyk.json
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccTiffDump" Results\MS_smCowsCmyk.tif
@if not "%ERRORLEVEL%"=="0" goto :fail

@ECHO Wrote Results\MS_smCowsCmyk.tif

@set "script_status=0"
@goto :done

:fail
@set "script_status=%ERRORLEVEL%"
@if "%script_status%"=="0" set "script_status=1"
:done
@if defined script_pushed popd
@endlocal & exit /b %script_status%
