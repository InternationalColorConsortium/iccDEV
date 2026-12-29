@echo off
setlocal DisableDelayedExpansion
rem Copyright (C) 2024-2026 International Color Consortium.
rem SPDX-License-Identifier: BSD-3-Clause
rem See LICENSE.md for the complete license text.
pushd "%~dp0"
if not "%errorlevel%"=="0" exit /b %errorlevel%
if exist "..\path.bat" call "..\path.bat"
if not "%errorlevel%"=="0" goto :fail

iccFromXml BT2100HlgFullScene.xml BT2100HlgFullScene.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml BT2100HlgNarrowScene.xml BT2100HlgNarrowScene.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml BT2100HlgFullDisplay.xml BT2100HlgFullDisplay.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml BT2100HlgNarrowDisplay.xml BT2100HlgNarrowDisplay.icc
if not "%errorlevel%"=="0" goto :fail

iccFromXml BT2100PQFullScene.xml BT2100PQFullScene.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml BT2100PQNarrowScene.xml BT2100PQNarrowScene.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml BT2100PQFullDisplay.xml BT2100PQFullDisplay.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml BT2100PQNarrowDisplay.xml BT2100PQNarrowDisplay.icc
if not "%errorlevel%"=="0" goto :fail

iccFromXml BT2100HlgSceneToDisplayLink.xml BT2100HlgSceneToDisplayLink.icc
if not "%errorlevel%"=="0" goto :fail
iccFromXml BT2100PQSceneToDisplayLink.xml BT2100PQSceneToDisplayLink.icc
if not "%errorlevel%"=="0" goto :fail

set "SCRIPT_STATUS=0"
goto :done

:fail
set "SCRIPT_STATUS=%errorlevel%"
if "%SCRIPT_STATUS%"=="0" set "SCRIPT_STATUS=1"

:done
popd
endlocal & exit /b %SCRIPT_STATUS%
