@echo off
@setlocal EnableExtensions DisableDelayedExpansion
@set "script_pushed="
@pushd "%~dp0"
@if not "%ERRORLEVEL%"=="0" goto :fail
@set "script_pushed=1"
@set "TOOLDIR="
@if exist "..\iccApplyNamedCmm.exe" set "TOOLDIR=..\"
echo ===========================================================================
echo Test of 17 channel overprint simulation
"%TOOLDIR%iccApplyNamedCmm" 17ChanData.txt 3 0 17ChanPart1.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail

@set "script_status=0"
@goto :done

:fail
@set "script_status=%ERRORLEVEL%"
@if "%script_status%"=="0" set "script_status=1"
:done
@if defined script_pushed popd
@endlocal & exit /b %script_status%
