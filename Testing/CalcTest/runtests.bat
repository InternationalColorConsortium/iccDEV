@echo off
rem Run the calculator rejection and execution cases through the CLI tools.
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
if exist "%~dp0..\path.bat" call "%~dp0..\path.bat"
set "status=%ERRORLEVEL%"
if not "%status%"=="0" goto failure
where iccFromXml
if not "%ERRORLEVEL%"=="0" goto missing_tool
where iccApplyNamedCmm
if not "%ERRORLEVEL%"=="0" goto missing_tool

call "%~dp0checkInvalidProfiles.bat"
set "status=%ERRORLEVEL%"
if not "%status%"=="0" goto failure
iccFromXml calcCheckInit.xml calcCheckInit.icc
set "status=%ERRORLEVEL%"
if not "%status%"=="0" goto failure
iccApplyNamedCmm -debugcalc rgbExercise8bit.txt 0 1 calcCheckInit.icc 1
set "status=%ERRORLEVEL%"
if not "%status%"=="0" goto failure
iccFromXml calcExercizeOps.xml calcExercizeOps.icc
set "status=%ERRORLEVEL%"
if not "%status%"=="0" goto failure
iccApplyNamedCmm -debugcalc rgbExercise8bit.txt 0 1 calcExercizeOps.icc 1
set "status=%ERRORLEVEL%"
if not "%status%"=="0" goto failure
popd
exit /b 0

:missing_tool
set "status=1"
:failure
echo CalcTest failed with exit status %status% 1>&2
popd
exit /b %status%
