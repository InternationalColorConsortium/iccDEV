@echo off
echo ===========================================================================
echo Test of 17 channel overprint simulation
iccApplyNamedCmm 17ChanData.txt 3 0 17ChanPart1.icc 1
@if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
