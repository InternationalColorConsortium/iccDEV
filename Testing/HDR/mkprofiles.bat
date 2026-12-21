@echo off
iccFromXml BT2100HlgFullScene.xml BT2100HlgFullScene.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml BT2100HlgNarrowScene.xml BT2100HlgNarrowScene.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml BT2100HlgFullDisplay.xml BT2100HlgFullDisplay.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml BT2100HlgNarrowDisplay.xml BT2100HlgNarrowDisplay.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

iccFromXml BT2100PQFullScene.xml BT2100PQFullScene.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml BT2100PQNarrowScene.xml BT2100PQNarrowScene.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml BT2100PQFullDisplay.xml BT2100PQFullDisplay.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml BT2100PQNarrowDisplay.xml BT2100PQNarrowDisplay.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%

iccFromXml BT2100HlgSceneToDisplayLink.xml BT2100HlgSceneToDisplayLink.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
iccFromXml BT2100PQSceneToDisplayLink.xml BT2100PQSceneToDisplayLink.icc
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
