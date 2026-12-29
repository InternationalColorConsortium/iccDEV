@setlocal EnableExtensions DisableDelayedExpansion
@set "script_pushed="
@pushd "%~dp0"
@if not "%ERRORLEVEL%"=="0" goto :fail
@set "script_pushed=1"
@set "TOOLDIR="
@if exist "..\iccFromXml.exe" set "TOOLDIR=..\"

"%TOOLDIR%iccFromXml" 6ChanSelect-MID.xml 6ChanSelect-MID.icc
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccFromXml" 18ChanWithSpots-MVIS.xml 18ChanWithSpots-MVIS.icc
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 CMYKSS-Numbered-Overprint.tif prev.tif 1 0 1 0 1 6ChanSelect-MID.icc 0 -ENV:bkgX 0.4014 -ENV:bkgY 0.2391 -ENV:bkgZ 0.0272 18ChanWithSpots-MVIS.icc 0 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail

@set "script_status=0"
@goto :done

:fail
@set "script_status=%ERRORLEVEL%"
@if "%script_status%"=="0" set "script_status=1"
:done
@if defined script_pushed popd
@endlocal & exit /b %script_status%
